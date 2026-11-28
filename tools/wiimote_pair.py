#!/usr/bin/env python3
"""Pareia um Wii Remote no Bluetooth do Windows (so biblioteca padrao).

O Windows pede um PIN ao parear o Wii Remote, e o controle nao tem um: o "PIN"
que ele espera e um endereco Bluetooth em bytes, que nao da para digitar na
tela de pareamento. Esta ferramenta faz o pareamento pela API Bluetooth do
Windows (bthprops), passando esse PIN.

    python tools/wiimote_pair.py            # procura, escolhe e pareia
    python tools/wiimote_pair.py --list     # so lista os Wii Remotes conhecidos
    python tools/wiimote_pair.py --remove   # esquece os Wii Remotes pareados
    python tools/wiimote_pair.py --temp     # pareamento temporario (botoes 1+2)

Como funciona: a busca comeca logo depois do Enter (o controle so fica em modo
de pareamento por uns 20 s) e, achando um Wii Remote novo, a autenticacao
responde o pedido de PIN pelo callback da API (BluetoothRegisterForAuthenticationEx),
com o PIN em bytes. Se ela falhar, ainda tenta ligar o servico HID direto, sem
autenticar (como o Dolphin faz), o que conecta sem gravar o pareamento.

Modos:
- Padrao (SYNC): aperte o botao vermelho SYNC, embaixo da tampa das pilhas.
  O PIN e o endereco do adaptador do PC e o pareamento fica gravado: depois,
  basta apertar qualquer botao do controle para ele reconectar.
- --temp (1+2): segure 1 e 2. O PIN e o endereco do proprio controle; ele
  precisa ser pareado de novo a cada vez.

Depois de pareado, o Wii Remote aparece como um controle HID e a ZSDK (backend
Windows) o usa como um Boomerang no jogador 1. As 4 luzes piscando = procurando;
uma luz acesa = o jogo esta lendo o controle.
"""
import ctypes
import sys
import time
from ctypes import wintypes

if sys.platform != "win32":
    sys.exit("So funciona no Windows.")

bt = ctypes.WinDLL("bthprops.cpl")

ULONGLONG = ctypes.c_ulonglong


class SYSTEMTIME(ctypes.Structure):
    _fields_ = [(n, wintypes.WORD) for n in
                ("wYear", "wMonth", "wDayOfWeek", "wDay", "wHour", "wMinute", "wSecond", "wMilliseconds")]


class BLUETOOTH_FIND_RADIO_PARAMS(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD)]


class BLUETOOTH_RADIO_INFO(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("address", ULONGLONG),
        ("szName", wintypes.WCHAR * 248),
        ("ulClassofDevice", wintypes.ULONG),
        ("lmpSubversion", wintypes.USHORT),
        ("manufacturer", wintypes.USHORT),
    ]


class BLUETOOTH_DEVICE_SEARCH_PARAMS(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("fReturnAuthenticated", wintypes.BOOL),
        ("fReturnRemembered", wintypes.BOOL),
        ("fReturnUnknown", wintypes.BOOL),
        ("fReturnConnected", wintypes.BOOL),
        ("fIssueInquiry", wintypes.BOOL),
        ("cTimeoutMultiplier", ctypes.c_ubyte),
        ("hRadio", wintypes.HANDLE),
    ]


class BLUETOOTH_DEVICE_INFO(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("Address", ULONGLONG),
        ("ulClassofDevice", wintypes.ULONG),
        ("fConnected", wintypes.BOOL),
        ("fRemembered", wintypes.BOOL),
        ("fAuthenticated", wintypes.BOOL),
        ("stLastSeen", SYSTEMTIME),
        ("stLastUsed", SYSTEMTIME),
        ("szName", wintypes.WCHAR * 248),
    ]


class GUID(ctypes.Structure):
    _fields_ = [("Data1", wintypes.DWORD), ("Data2", wintypes.WORD), ("Data3", wintypes.WORD),
                ("Data4", ctypes.c_ubyte * 8)]


# {00001124-0000-1000-8000-00805F9B34FB}: Human Interface Device (HID).
HID_SERVICE = GUID(0x00001124, 0x0000, 0x1000, (ctypes.c_ubyte * 8)(0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB))
BLUETOOTH_SERVICE_ENABLE = 0x01

bt.BluetoothFindFirstRadio.restype = wintypes.HANDLE
bt.BluetoothFindFirstRadio.argtypes = [ctypes.POINTER(BLUETOOTH_FIND_RADIO_PARAMS), ctypes.POINTER(wintypes.HANDLE)]
bt.BluetoothFindRadioClose.argtypes = [wintypes.HANDLE]
bt.BluetoothGetRadioInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(BLUETOOTH_RADIO_INFO)]
bt.BluetoothFindFirstDevice.restype = wintypes.HANDLE
bt.BluetoothFindFirstDevice.argtypes = [ctypes.POINTER(BLUETOOTH_DEVICE_SEARCH_PARAMS), ctypes.POINTER(BLUETOOTH_DEVICE_INFO)]
bt.BluetoothFindNextDevice.argtypes = [wintypes.HANDLE, ctypes.POINTER(BLUETOOTH_DEVICE_INFO)]
bt.BluetoothFindDeviceClose.argtypes = [wintypes.HANDLE]
bt.BluetoothRemoveDevice.argtypes = [ctypes.POINTER(ULONGLONG)]
bt.BluetoothAuthenticateDevice.argtypes = [wintypes.HWND, wintypes.HANDLE, ctypes.POINTER(BLUETOOTH_DEVICE_INFO),
                                           ctypes.c_wchar_p, wintypes.ULONG]
bt.BluetoothSetServiceState.argtypes = [wintypes.HANDLE, ctypes.POINTER(BLUETOOTH_DEVICE_INFO),
                                        ctypes.POINTER(GUID), wintypes.DWORD]

# So o Wii Remote (RVL-CNT-01 e RVL-CNT-01-TR); a Balance Board (RVL-WBC-01) tem
# o mesmo VID:PID, mas nao e um controle.
WIIMOTE_NAMES = ("Nintendo RVL-CNT-01",)


def fmt_addr(a):
    return ":".join("%02X" % ((a >> (8 * i)) & 0xFF) for i in range(5, -1, -1))


def first_radio():
    params = BLUETOOTH_FIND_RADIO_PARAMS(ctypes.sizeof(BLUETOOTH_FIND_RADIO_PARAMS))
    radio = wintypes.HANDLE()
    find = bt.BluetoothFindFirstRadio(ctypes.byref(params), ctypes.byref(radio))
    if not find:
        return None, None
    bt.BluetoothFindRadioClose(find)
    info = BLUETOOTH_RADIO_INFO()
    info.dwSize = ctypes.sizeof(BLUETOOTH_RADIO_INFO)
    if bt.BluetoothGetRadioInfo(radio, ctypes.byref(info)) != 0:
        return radio, None
    return radio, info


def devices(radio, inquiry, timeout_mult=4):
    """Dispositivos visiveis (com `inquiry`, procura novos: ~1,28 s por unidade)."""
    p = BLUETOOTH_DEVICE_SEARCH_PARAMS()
    p.dwSize = ctypes.sizeof(p)
    p.fReturnAuthenticated = p.fReturnRemembered = p.fReturnUnknown = p.fReturnConnected = True
    p.fIssueInquiry = inquiry
    p.cTimeoutMultiplier = timeout_mult
    p.hRadio = radio
    d = BLUETOOTH_DEVICE_INFO()
    d.dwSize = ctypes.sizeof(d)
    out = []
    find = bt.BluetoothFindFirstDevice(ctypes.byref(p), ctypes.byref(d))
    if not find:
        return out
    while True:
        copy = BLUETOOTH_DEVICE_INFO()
        ctypes.pointer(copy)[0] = d
        out.append(copy)
        d = BLUETOOTH_DEVICE_INFO()
        d.dwSize = ctypes.sizeof(d)
        if not bt.BluetoothFindNextDevice(find, ctypes.byref(d)):
            break
    bt.BluetoothFindDeviceClose(find)
    return out


def is_wiimote(d):
    return d.szName.startswith(WIIMOTE_NAMES)


def describe(d):
    state = "conectado" if d.fConnected else ("pareado" if d.fAuthenticated or d.fRemembered else "novo")
    return "%s  %s  (%s)" % (d.szName or "?", fmt_addr(d.Address), state)


def pin_from(addr):
    """O PIN do Wii Remote: os 6 bytes do endereco, do menos significativo ao mais."""
    return "".join(chr((addr >> (8 * i)) & 0xFF) for i in range(6))


def remove(d):
    a = ULONGLONG(d.Address)
    return bt.BluetoothRemoveDevice(ctypes.byref(a)) == 0


# ---------------------------------------------------------------------------
# Autenticacao pelo callback (Windows 10/11): o PIN vai em bytes, sem janela.
# ---------------------------------------------------------------------------

AUTH_LEGACY = 1
AUTH_NUMERIC_COMPARISON = 3
AUTH_PASSKEY_NOTIFICATION = 4
MITM_NOT_REQUIRED = 0


class BLUETOOTH_AUTHENTICATION_CALLBACK_PARAMS(ctypes.Structure):
    _fields_ = [
        ("deviceInfo", BLUETOOTH_DEVICE_INFO),
        ("authenticationMethod", ctypes.c_int),
        ("ioCapability", ctypes.c_int),
        ("authenticationRequirements", ctypes.c_int),
        ("value", wintypes.ULONG),  # Numeric_Value / Passkey
    ]


class BLUETOOTH_PIN_INFO(ctypes.Structure):
    _fields_ = [("pin", ctypes.c_ubyte * 16), ("pinLength", ctypes.c_ubyte)]


class _AUTH_UNION(ctypes.Union):
    _fields_ = [("pinInfo", BLUETOOTH_PIN_INFO),
                ("oob", ctypes.c_ubyte * 32),
                ("numeric", wintypes.ULONG)]


class BLUETOOTH_AUTHENTICATE_RESPONSE(ctypes.Structure):
    _fields_ = [
        ("bthAddressRemote", ULONGLONG),
        ("authMethod", ctypes.c_int),
        ("u", _AUTH_UNION),
        ("negativeResponse", ctypes.c_ubyte),
    ]


AUTH_CALLBACK = ctypes.WINFUNCTYPE(wintypes.BOOL, ctypes.c_void_p, ctypes.POINTER(BLUETOOTH_AUTHENTICATION_CALLBACK_PARAMS))
bt.BluetoothRegisterForAuthenticationEx.argtypes = [ctypes.POINTER(BLUETOOTH_DEVICE_INFO), ctypes.POINTER(wintypes.HANDLE),
                                                    AUTH_CALLBACK, ctypes.c_void_p]
bt.BluetoothUnregisterAuthentication.argtypes = [wintypes.HANDLE]
bt.BluetoothSendAuthenticationResponseEx.argtypes = [wintypes.HANDLE, ctypes.POINTER(BLUETOOTH_AUTHENTICATE_RESPONSE)]
bt.BluetoothAuthenticateDeviceEx.argtypes = [wintypes.HWND, wintypes.HANDLE, ctypes.POINTER(BLUETOOTH_DEVICE_INFO),
                                             ctypes.c_void_p, ctypes.c_int]


def authenticate(radio, d, pin_addr):
    """Pareia `d` respondendo o pedido de PIN com os 6 bytes de `pin_addr`."""
    pin = [(pin_addr >> (8 * i)) & 0xFF for i in range(6)]
    asked = []

    def on_auth(_param, p):
        method = p.contents.authenticationMethod
        asked.append(method)
        r = BLUETOOTH_AUTHENTICATE_RESPONSE()
        r.bthAddressRemote = p.contents.deviceInfo.Address
        r.authMethod = method
        if method == AUTH_LEGACY:
            for i, b in enumerate(pin):
                r.u.pinInfo.pin[i] = b
            r.u.pinInfo.pinLength = 6
        elif method in (AUTH_NUMERIC_COMPARISON, AUTH_PASSKEY_NOTIFICATION):
            r.u.numeric = p.contents.value
        err = bt.BluetoothSendAuthenticationResponseEx(radio, ctypes.byref(r))
        print("    pedido de autenticacao (metodo %d), resposta: %s" % (method, "ok" if err == 0 else "erro %d" % err))
        return True

    cb = AUTH_CALLBACK(on_auth)
    reg = wintypes.HANDLE()
    err = bt.BluetoothRegisterForAuthenticationEx(ctypes.byref(d), ctypes.byref(reg), cb, None)
    if err != 0:
        return "nao consegui registrar a autenticacao (erro %d)" % err
    try:
        err = bt.BluetoothAuthenticateDeviceEx(None, radio, ctypes.byref(d), None, MITM_NOT_REQUIRED)
    finally:
        bt.BluetoothUnregisterAuthentication(reg)
    if err in (0, 183):  # 183: ja autenticado
        return None
    hint = "" if asked else " (o Wii Remote nao pediu PIN: provavelmente saiu do modo de pareamento)"
    return "falhou ao autenticar (erro %d)%s" % (err, hint)


def enable_hid(radio, d):
    err = bt.BluetoothSetServiceState(radio, ctypes.byref(d), ctypes.byref(HID_SERVICE), BLUETOOTH_SERVICE_ENABLE)
    return None if err in (0, 183) else "nao liguei o servico HID (erro %d)" % err


def scan_for_new(radio, seconds):
    """Procura ate achar um Wii Remote que ainda nao esta pareado (ciclos curtos)."""
    end = time.time() + seconds
    n = 0
    while time.time() < end:
        n += 1
        found = [d for d in devices(radio, True, timeout_mult=2) if is_wiimote(d)]
        new = [d for d in found if not d.fConnected and not d.fRemembered and not d.fAuthenticated]
        print("  busca %d: %s" % (n, ", ".join(describe(d) for d in found) or "nada"))
        if new:
            return new
    return []


def main():
    args = set(sys.argv[1:])
    radio, info = first_radio()
    if not radio or not info:
        sys.exit("Nenhum adaptador Bluetooth encontrado (ou ele esta desligado).")
    print("Adaptador: %s  %s" % (info.szName, fmt_addr(info.address)))

    known = [d for d in devices(radio, False) if is_wiimote(d)]
    if "--list" in args or "--remove" in args:
        if not known:
            print("Nenhum Wii Remote conhecido.")
        for d in known:
            print("  " + describe(d))
            if "--remove" in args:
                print("    removido" if remove(d) else "    nao consegui remover")
        return

    # Pareamentos antigos (ou feitos pela tela do Windows, com o PIN errado) atrapalham.
    for d in known:
        if not d.fConnected:
            print("Esquecendo o pareamento antigo de %s..." % fmt_addr(d.Address))
            remove(d)

    temp = "--temp" in args
    print()
    if temp:
        print("Quando eu pedir, segure os botoes 1 e 2 do Wii Remote (as luzes piscam).")
    else:
        print("Quando eu pedir, aperte o botao vermelho SYNC (embaixo da tampa das pilhas).")
    print("O controle fica no modo de pareamento por uns 20 segundos.")
    input("Pressione Enter e, em seguida, aperte o botao...")
    print("Procurando (aperte agora!)...")

    candidates = scan_for_new(radio, 25)
    if not candidates:
        sys.exit("Nenhum Wii Remote novo encontrado. Rode de novo e aperte o botao logo depois do Enter.")
    if len(candidates) == 1:
        d = candidates[0]
    else:
        for i, c in enumerate(candidates):
            print("  [%d] %s" % (i + 1, describe(c)))
        k = input("Qual? [1] ").strip() or "1"
        d = candidates[int(k) - 1]
    print("Pareando %s..." % describe(d))

    # SYNC: o PIN e o endereco do PC (pareamento permanente). 1+2: o do controle.
    err = authenticate(radio, d, d.Address if temp else info.address)
    if err:
        print("  " + err)
        print("  Tentando conectar sem autenticar (como o Dolphin faz)...")
    err2 = enable_hid(radio, d)
    if err2:
        sys.exit("Nao deu: %s. Rode de novo e aperte o botao logo depois do Enter." % err2)

    print("\nConectado! Em alguns segundos o Windows instala o controle HID.")
    if err:
        print("Sem pareamento gravado: se desconectar, rode a ferramenta de novo.")
    elif temp:
        print("Pareamento temporario: repita com 1+2 na proxima vez.")
    else:
        print("Da proxima vez, basta apertar um botao do Wii Remote para ele reconectar.")
    print("Abra o jogo: com o Wii Remote conectado, o jogador 1 vira um Boomerang (uma luz acesa).")


if __name__ == "__main__":
    main()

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
    python tools/wiimote_pair.py --test     # le o controle como o jogo (confere a conexao)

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


def authenticate_legacy(radio, d, pin_addr, timeout=15.0):
    """BluetoothAuthenticateDevice (API antiga) com o PIN em bytes, numa thread
    com limite de tempo: em alguns sistemas ela fica esperando uma janela."""
    import threading
    pin = pin_from(pin_addr)
    result = []

    def run():
        result.append(bt.BluetoothAuthenticateDevice(None, radio, ctypes.byref(d), pin, 6))

    t = threading.Thread(target=run, daemon=True)
    t.start()
    t.join(timeout)
    if not result:
        return "a API antiga nao respondeu em %d s" % timeout
    if result[0] in (0, 183):
        return None
    return "a API antiga falhou (erro %d)" % result[0]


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


# ---------------------------------------------------------------------------
# --test: le o Wii Remote como a ZSDK le (HID), para conferir a conexao.
# ---------------------------------------------------------------------------

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
hid = ctypes.WinDLL("hid")
setup = ctypes.WinDLL("setupapi")

GENERIC_RW = 0x80000000 | 0x40000000
SHARE_RW = 0x1 | 0x2
OPEN_EXISTING = 3
FILE_FLAG_OVERLAPPED = 0x40000000
INVALID_HANDLE = ctypes.c_void_p(-1).value
DIGCF_PRESENT_INTERFACE = 0x2 | 0x10


class SP_DEVICE_INTERFACE_DATA(ctypes.Structure):
    _fields_ = [("cbSize", wintypes.DWORD), ("InterfaceClassGuid", GUID), ("Flags", wintypes.DWORD),
                ("Reserved", ctypes.c_void_p)]


class HIDD_ATTRIBUTES(ctypes.Structure):
    _fields_ = [("Size", wintypes.ULONG), ("VendorID", wintypes.USHORT), ("ProductID", wintypes.USHORT),
                ("VersionNumber", wintypes.USHORT)]


class OVERLAPPED(ctypes.Structure):
    _fields_ = [("Internal", ctypes.c_void_p), ("InternalHigh", ctypes.c_void_p), ("Offset", wintypes.DWORD),
                ("OffsetHigh", wintypes.DWORD), ("hEvent", wintypes.HANDLE)]


setup.SetupDiGetClassDevsW.restype = ctypes.c_void_p
setup.SetupDiGetClassDevsW.argtypes = [ctypes.POINTER(GUID), ctypes.c_wchar_p, wintypes.HWND, wintypes.DWORD]
setup.SetupDiEnumDeviceInterfaces.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(GUID), wintypes.DWORD,
                                              ctypes.POINTER(SP_DEVICE_INTERFACE_DATA)]
setup.SetupDiGetDeviceInterfaceDetailW.argtypes = [ctypes.c_void_p, ctypes.POINTER(SP_DEVICE_INTERFACE_DATA),
                                                   ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD),
                                                   ctypes.c_void_p]
setup.SetupDiDestroyDeviceInfoList.argtypes = [ctypes.c_void_p]
k32.CreateFileW.restype = wintypes.HANDLE
k32.CreateFileW.argtypes = [ctypes.c_wchar_p, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD,
                            wintypes.DWORD, wintypes.HANDLE]
k32.CreateEventW.restype = wintypes.HANDLE
k32.ReadFile.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p, ctypes.POINTER(OVERLAPPED)]
k32.WriteFile.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p, ctypes.POINTER(OVERLAPPED)]
k32.GetOverlappedResult.argtypes = [wintypes.HANDLE, ctypes.POINTER(OVERLAPPED), ctypes.POINTER(wintypes.DWORD), wintypes.BOOL]
k32.CancelIo.argtypes = [wintypes.HANDLE]
hid.HidD_GetAttributes.argtypes = [wintypes.HANDLE, ctypes.POINTER(HIDD_ATTRIBUTES)]
hid.HidD_GetProductString.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.ULONG]
hid.HidD_SetOutputReport.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.ULONG]


def hid_wiimotes():
    """Caminhos HID dos Wii Remotes conectados agora (sem a Balance Board)."""
    g = GUID()
    hid.HidD_GetHidGuid(ctypes.byref(g))
    info = setup.SetupDiGetClassDevsW(ctypes.byref(g), None, None, DIGCF_PRESENT_INTERFACE)
    out = []
    i = 0
    while True:
        ifd = SP_DEVICE_INTERFACE_DATA()
        ifd.cbSize = ctypes.sizeof(ifd)
        if not setup.SetupDiEnumDeviceInterfaces(info, None, ctypes.byref(g), i, ctypes.byref(ifd)):
            break
        i += 1
        size = wintypes.DWORD()
        setup.SetupDiGetDeviceInterfaceDetailW(info, ctypes.byref(ifd), None, 0, ctypes.byref(size), None)
        buf = ctypes.create_string_buffer(size.value)
        ctypes.cast(buf, ctypes.POINTER(wintypes.DWORD))[0] = 8 if ctypes.sizeof(ctypes.c_void_p) == 8 else 6
        if not setup.SetupDiGetDeviceInterfaceDetailW(info, ctypes.byref(ifd), buf, size, None, None):
            continue
        path = ctypes.wstring_at(ctypes.addressof(buf) + 4)
        h = k32.CreateFileW(path, GENERIC_RW, SHARE_RW, None, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, None)
        if h in (None, INVALID_HANDLE):
            continue
        a = HIDD_ATTRIBUTES()
        a.Size = ctypes.sizeof(a)
        if hid.HidD_GetAttributes(h, ctypes.byref(a)) and a.VendorID == 0x057E and a.ProductID in (0x0306, 0x0330):
            name = ctypes.create_unicode_buffer(128)
            hid.HidD_GetProductString(h, name, ctypes.sizeof(name))
            if "WBC" not in name.value:
                out.append((path, name.value))
        k32.CloseHandle(h)
    setup.SetupDiDestroyDeviceInfoList(info)
    return out


def hid_test(seconds=15):
    found = hid_wiimotes()
    if not found:
        print("Nenhum Wii Remote conectado como HID agora.")
        print("Aperte um botao do controle (ou SYNC) e rode --test de novo em seguida.")
        return
    path, name = found[0]
    print("Abrindo %s (%s)" % (name or "Wii Remote", path))
    h = k32.CreateFileW(path, GENERIC_RW, SHARE_RW, None, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, None)
    ev = k32.CreateEventW(None, True, False, None)

    def send(data):
        buf = (ctypes.c_ubyte * 22)(*data)
        ov = OVERLAPPED()
        ov.hEvent = ev
        ok = k32.WriteFile(h, buf, 22, None, ctypes.byref(ov))
        if not ok and ctypes.get_last_error() == 997:  # pendente
            ok = k32.WaitForSingleObject(ev, 500) == 0
        how = "WriteFile"
        if not ok:
            ok = hid.HidD_SetOutputReport(h, buf, 22)
            how = "HidD_SetOutputReport"
        print("  enviado %s por %s: %s" % (bytes(data[:3]).hex(), how, "ok" if ok else "FALHOU"))

    send([0x11, 0x10])            # luz 1
    send([0x12, 0x04, 0x31])      # botoes + acelerometro, continuo
    print("Lendo por %d s (mexa o controle e aperte botoes)..." % seconds)
    end = time.time() + seconds
    last = 0
    count = 0
    while time.time() < end:
        buf = (ctypes.c_ubyte * 22)()
        ov = OVERLAPPED()
        ov.hEvent = ev
        k32.ReadFile(h, buf, 22, None, ctypes.byref(ov))
        if k32.WaitForSingleObject(ev, 1000) != 0:
            k32.CancelIo(h)
            print("  (nada chegou em 1 s)")
            continue
        got = wintypes.DWORD()
        if not k32.GetOverlappedResult(h, ctypes.byref(ov), ctypes.byref(got), False):
            print("  leitura falhou: o controle desconectou?")
            break
        count += 1
        r = bytes(buf)
        if time.time() - last > 0.25:
            last = time.time()
            if r[0] == 0x31:
                print("  rel 0x31  botoes %02x%02x  acel %3d %3d %3d" % (r[1], r[2], r[3], r[4], r[5]))
            else:
                print("  rel 0x%02x  %s" % (r[0], r[1:8].hex()))
    k32.CloseHandle(h)
    print("%d relatorios lidos." % count)


def main():
    args = set(sys.argv[1:])
    radio, info = first_radio()
    if not radio or not info:
        sys.exit("Nenhum adaptador Bluetooth encontrado (ou ele esta desligado).")
    print("Adaptador: %s  %s" % (info.szName, fmt_addr(info.address)))

    if "--test" in args:
        hid_test()
        return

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
    pin_addr = d.Address if temp else info.address
    err = authenticate_legacy(radio, d, pin_addr)
    if err:
        print("  " + err + "; tentando a API nova...")
        err = authenticate(radio, d, pin_addr)
    if err:
        print("  " + err)
        print("  Tentando conectar sem autenticar (como o Dolphin faz)...")
    else:
        print("  autenticado")
    err2 = enable_hid(radio, d)
    if err2:
        sys.exit("Nao deu: %s. Rode de novo e aperte o botao logo depois do Enter." % err2)

    print()
    print("Esperando o Windows instalar o controle HID...")
    end = time.time() + 20
    while time.time() < end and not hid_wiimotes():
        time.sleep(1.0)
    if not hid_wiimotes():
        sys.exit("O controle nao apareceu como HID. Rode de novo (de preferencia com --temp, segurando 1+2).")
    hid_test(8)
    print()
    if err:
        print("Conectado, mas sem pareamento gravado: ao desligar, rode a ferramenta de novo.")
    elif temp:
        print("Pareamento temporario: repita com 1+2 na proxima vez.")
    else:
        print("Pareado. Para reconectar depois: aperte um botao do Wii Remote e confira com --test.")
    print("Deixe o controle ligado e abra o jogo: o jogador 1 vira um Boomerang (luz 1 acesa).")


if __name__ == "__main__":
    main()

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


def pair(radio, radio_info, d, temp):
    pin = pin_from(d.Address if temp else radio_info.address)
    err = bt.BluetoothAuthenticateDevice(None, radio, ctypes.byref(d), pin, 6)
    if err not in (0, 183):  # 183: ja autenticado
        return "falhou ao autenticar (erro %d)" % err
    err = bt.BluetoothSetServiceState(radio, ctypes.byref(d), ctypes.byref(HID_SERVICE), BLUETOOTH_SERVICE_ENABLE)
    if err not in (0, 183):
        return "pareou, mas nao ligou o servico HID (erro %d)" % err
    return None


def main():
    args = set(sys.argv[1:])
    radio, info = first_radio()
    if not radio or not info:
        sys.exit("Nenhum adaptador Bluetooth encontrado (ou ele esta desligado).")
    print("Adaptador: %s  %s" % (info.szName, fmt_addr(info.address)))

    if "--list" in args or "--remove" in args:
        found = [d for d in devices(radio, False) if is_wiimote(d)]
        if not found:
            print("Nenhum Wii Remote conhecido.")
        for d in found:
            print("  " + describe(d))
            if "--remove" in args:
                print("    removido" if remove(d) else "    nao consegui remover")
        return

    temp = "--temp" in args
    if temp:
        print("\nSegure os botoes 1 e 2 do Wii Remote (as luzes vao piscar).")
    else:
        print("\nAperte o botao vermelho SYNC (embaixo da tampa das pilhas). As luzes vao piscar.")
    input("Pressione Enter assim que as luzes comecarem a piscar...")

    candidates = []
    for attempt in range(4):
        print("Procurando... (%d/4)" % (attempt + 1))
        candidates = [d for d in devices(radio, True) if is_wiimote(d)]
        if candidates:
            break
    if not candidates:
        sys.exit("Nenhum Wii Remote encontrado. Aperte SYNC (ou 1+2) de novo e rode outra vez.")

    if len(candidates) == 1:
        d = candidates[0]
    else:
        for i, c in enumerate(candidates):
            print("  [%d] %s" % (i + 1, describe(c)))
        k = input("Qual? [1] ").strip() or "1"
        d = candidates[int(k) - 1]
    print("Wii Remote: " + describe(d))

    if d.fRemembered or d.fAuthenticated:
        # Um pareamento antigo (ou feito pela tela do Windows, com PIN errado) atrapalha.
        print("Esquecendo o pareamento anterior...")
        remove(d)
        time.sleep(1.0)
        again = [c for c in devices(radio, True) if c.Address == d.Address]
        if again:
            d = again[0]

    err = pair(radio, info, d, temp)
    if err:
        sys.exit("Nao deu: " + err + ". Aperte SYNC de novo e rode outra vez.")
    print("\nPareado! Em alguns segundos o Windows instala o controle HID.")
    if temp:
        print("Pareamento temporario: repita com 1+2 na proxima vez.")
    else:
        print("Da proxima vez, basta apertar um botao do Wii Remote para ele reconectar.")
    print("Abra o jogo: com o Wii Remote conectado, o jogador 1 vira um Boomerang (uma luz acesa).")


if __name__ == "__main__":
    main()

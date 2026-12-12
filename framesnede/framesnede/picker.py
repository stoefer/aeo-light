"""Windows-mapvenster. Op andere systemen blijft de lijst in de browser."""

from __future__ import annotations

import os


def windows_drives() -> list[str]:
    if os.name != "nt":
        return []
    import ctypes

    mask = int(ctypes.windll.kernel32.GetLogicalDrives())
    return [f"{chr(65 + index)}:\\" for index in range(26) if mask & (1 << index)]


def pick_folder(title: str, initial: str | None = None) -> str | None:
    """Toon het Windows-mapvenster.

    None betekent dat de gebruiker annuleerde. Een ander systeem roept dit niet aan.
    """

    if os.name != "nt":
        raise OSError("Geen Windows-mapvenster.")
    return _pick_folder_dialog(title, initial or "")


def _pick_folder_dialog(title: str, initial: str) -> str | None:
    import ctypes
    from ctypes import POINTER, byref, c_long, c_void_p, wintypes

    ole32 = ctypes.WinDLL("ole32", use_last_error=True)
    shell32 = ctypes.WinDLL("shell32", use_last_error=True)
    user32 = ctypes.WinDLL("user32", use_last_error=True)

    class GUID(ctypes.Structure):
        _fields_ = [
            ("Data1", wintypes.DWORD),
            ("Data2", wintypes.WORD),
            ("Data3", wintypes.WORD),
            ("Data4", wintypes.BYTE * 8),
        ]

    def guid(text: str) -> GUID:
        value = GUID()
        ole32.CLSIDFromString.argtypes = [wintypes.LPCWSTR, POINTER(GUID)]
        ole32.CLSIDFromString.restype = c_long
        if ole32.CLSIDFromString(text, byref(value)) != 0:
            raise OSError("Kan het Windows-mapvenster niet openen.")
        return value

    clsid = guid("{DC1C5A9C-E88A-4dde-A5A1-60F82A20AEF7}")
    dialog_iid = guid("{D57C7288-D4AD-4768-BE02-9D969532D960}")
    item_iid = guid("{43826D1E-E718-42EE-BC55-A1E261C37BFE}")

    ole32.CoInitialize.argtypes = [c_void_p]
    ole32.CoInitialize.restype = c_long
    ole32.CoUninitialize.argtypes = []
    ole32.CoUninitialize.restype = None
    started = ole32.CoInitialize(None)
    # RPC_E_CHANGED_MODE: COM stond al anders ingesteld. Dan geen eigen CoUninitialize.
    changed_mode = (started & 0xFFFFFFFF) == 0x80010106
    if started < 0 and not changed_mode:
        raise OSError("Kan het Windows-mapvenster niet openen.")
    own_com = not changed_mode

    dialog = c_void_p()
    opened = False
    try:
        ole32.CoCreateInstance.argtypes = [
            POINTER(GUID),
            c_void_p,
            wintypes.DWORD,
            POINTER(GUID),
            POINTER(c_void_p),
        ]
        ole32.CoCreateInstance.restype = c_long
        created = ole32.CoCreateInstance(byref(clsid), None, 1, byref(dialog_iid), byref(dialog))
        if created != 0 or not dialog:
            raise OSError("Kan het Windows-mapvenster niet openen.")

        def com(pointer, index, restype, *argtypes):
            table = ctypes.cast(pointer, POINTER(POINTER(c_void_p)))[0]
            return ctypes.WINFUNCTYPE(restype, c_void_p, *argtypes)(table[index])

        opened = True
        set_options = com(dialog, 9, c_long, wintypes.DWORD)
        set_folder = com(dialog, 12, c_long, c_void_p)
        set_title = com(dialog, 17, c_long, wintypes.LPCWSTR)
        get_result = com(dialog, 20, c_long, POINTER(c_void_p))
        show = com(dialog, 3, c_long, wintypes.HWND)

        # Alleen een bestaande map op een echte schijf. De werkmap blijft staan.
        if set_options(dialog, 0x20 | 0x40 | 0x800 | 0x8) != 0:
            raise OSError("Kan het Windows-mapvenster niet openen.")
        set_title(dialog, title)
        _use_initial_folder(shell32, set_folder, dialog, item_iid, initial)

        shown = show(dialog, user32.GetForegroundWindow())
        if (shown & 0xFFFFFFFF) == 0x800704C7:
            return None
        if shown != 0:
            raise OSError("Kan het Windows-mapvenster niet openen.")

        item = c_void_p()
        if get_result(dialog, byref(item)) != 0 or not item:
            raise OSError("De gekozen map kon niet gelezen worden.")
        try:
            return _item_path(ole32, item)
        finally:
            com(item, 2, wintypes.ULONG)(item)
    finally:
        if opened:
            com(dialog, 2, wintypes.ULONG)(dialog)
        if own_com:
            ole32.CoUninitialize()


def _use_initial_folder(shell32, set_folder, dialog, item_iid, initial: str) -> None:
    import ctypes
    from ctypes import POINTER, byref, c_long, c_void_p, wintypes

    if not initial:
        return
    shell32.SHCreateItemFromParsingName.argtypes = [
        wintypes.LPCWSTR,
        c_void_p,
        POINTER(type(item_iid)),
        POINTER(c_void_p),
    ]
    shell32.SHCreateItemFromParsingName.restype = c_long
    item = c_void_p()
    if shell32.SHCreateItemFromParsingName(initial, None, byref(item_iid), byref(item)) != 0 or not item:
        return
    try:
        set_folder(dialog, item)
    finally:
        table = ctypes.cast(item, POINTER(POINTER(c_void_p)))[0]
        ctypes.WINFUNCTYPE(wintypes.ULONG, c_void_p)(table[2])(item)


def _item_path(ole32, item) -> str:
    import ctypes
    from ctypes import POINTER, byref, c_long, c_void_p, wintypes

    table = ctypes.cast(item, POINTER(POINTER(c_void_p)))[0]
    get_name = ctypes.WINFUNCTYPE(c_long, c_void_p, wintypes.DWORD, POINTER(c_void_p))(table[5])
    raw = c_void_p()
    if get_name(item, 0x80058000, byref(raw)) != 0 or not raw:
        raise OSError("De gekozen map kon niet gelezen worden.")
    try:
        return ctypes.wstring_at(raw)
    finally:
        ole32.CoTaskMemFree.argtypes = [c_void_p]
        ole32.CoTaskMemFree.restype = None
        ole32.CoTaskMemFree(raw)

#!/usr/bin/env python3
"""
Demonworld: Reborn — Kampagne.exe Win10/11 Startup-Crash-Patch (v1.31)

Behebt den Access-Violation-Absturz (0xC0000005 @ 0x00439681) beim Starten einer
Kampagne unter Windows 10/11:
  Kampagne.exe erzeugt via MSVC-1997 tmpnam(NULL) einen Shared-Memory-Namen mit
  fuehrendem Backslash ("\s123.1") fuer CreateFileMappingA. Unter Windows NT/10/11
  schlaegt dies fehl -> MapViewOfFile(NULL) -> memset(NULL, 0xFF, 1000) -> Crash.

Patch (5 Bytes @ VA 0x0040D733 / File-Offset 0x0000CB33):
  Alt: A1 BC 13 AD 00   (redundantes mov eax, [0x00AD13BC])
  Neu: C6 00 5F 90 90   (mov byte ptr [eax], '_'; nop; nop)

Verwendung:
  python patch_kampagne_tmpnam.py "Pfad\zu\Kampagne.exe"
"""

import shutil
import sys
from pathlib import Path

FILE_OFFSET = 0x0000CB33  # VA 0x0040D733 (.text VA=0x401000, Raw=0x400)
ORIG_BYTES = bytes.fromhex("A1 BC 13 AD 00")
PATCH_BYTES = bytes.fromhex("C6 00 5F 90 90")


def main() -> int:
    if len(sys.argv) != 2:
        print("Verwendung: python patch_kampagne_tmpnam.py <Pfad-zu-Kampagne.exe>")
        return 1

    target = Path(sys.argv[1])
    if not target.is_file():
        print(f"Fehler: Datei nicht gefunden: {target}")
        return 1

    data = bytearray(target.read_bytes())
    if len(data) < FILE_OFFSET + 5:
        print("Fehler: Datei ist zu klein fuer Kampagne.exe (v1.31).")
        return 1

    current = bytes(data[FILE_OFFSET : FILE_OFFSET + 5])
    if current == PATCH_BYTES:
        print("Hinweis: Kampagne.exe ist bereits gepatcht.")
        return 0
    if current != ORIG_BYTES:
        print(
            f"Fehler: Unerwartete Bytes an Offset 0x{FILE_OFFSET:06X}: {current.hex()} "
            f"(erwartet: {ORIG_BYTES.hex()}). Falsche Spielversion?"
        )
        return 1

    backup = target.with_name(target.stem + "_backup" + target.suffix)
    if not backup.exists():
        shutil.copy2(target, backup)
        print(f"Backup erstellt: {backup}")

    data[FILE_OFFSET : FILE_OFFSET + 5] = PATCH_BYTES
    target.write_bytes(data)
    print(f"Erfolgreich gepatcht: {target}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

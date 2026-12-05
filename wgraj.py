import subprocess
import sys
from pathlib import Path, PurePosixPath

KORZEN = Path(__file__).resolve().parent
FOLDERY = ("modul", "bramka")


class Wgrywarka:
    def __init__(self, port):
        self.port = port
        self.utworzone = set()

    def mpremote(self, *argumenty):
        polecenie = [sys.executable, "-m", "mpremote", "connect", self.port, *argumenty]
        return subprocess.run(polecenie, capture_output=True, text=True)

    def wgraj_folder(self, zrodlo, baza):
        for plik in sorted(zrodlo.rglob("*.py")):
            self.wgraj_plik(plik, PurePosixPath(plik.relative_to(baza).as_posix()))

    def wgraj_plik(self, plik, cel):
        for katalog in reversed(cel.parents[:-1]):
            if katalog not in self.utworzone:
                self.mpremote("mkdir", f":{katalog}")
                self.utworzone.add(katalog)
        print(f"{plik.relative_to(KORZEN).as_posix()} -> :{cel}")
        wynik = self.mpremote("cp", str(plik), f":{cel}")
        if wynik.returncode:
            sys.exit(f"Blad przy {plik.name}:\n{wynik.stderr or wynik.stdout}")

    def pokaz_pliki(self):
        print("Gotowe. Na plytce:")
        print(self.mpremote("ls").stdout)


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in FOLDERY:
        sys.exit("Uzycie: python wgraj.py modul|bramka PORT\n"
                 "np.    python wgraj.py modul COM3\n"
                 "       python wgraj.py modul /dev/cu.usbmodem5B910690971")
    folder, port = sys.argv[1:]
    wgrywarka = Wgrywarka(port)
    wgrywarka.wgraj_folder(KORZEN / folder, KORZEN / folder)
    wgrywarka.wgraj_folder(KORZEN / "wspolne", KORZEN)
    wgrywarka.pokaz_pliki()


if __name__ == "__main__":
    main()

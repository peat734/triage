import struct


class ADXL345:
    ADRES = 0x53
    ID_UKLADU = 0xE5

    _REJESTR_ID = 0x00
    _CZESTOTLIWOSC = 0x2C
    _ZASILANIE = 0x2D
    _FORMAT_DANYCH = 0x31
    _DANE = 0x32

    _100HZ = 0x0A
    _POMIAR = 0x08
    _PELNA_ROZDZIELCZOSC = 0x08
    _G_NA_JEDNOSTKE = 0.0039

    def __init__(self, i2c, adres=ADRES):
        self.i2c = i2c
        self.adres = adres
        if self._czytaj(self._REJESTR_ID, 1)[0] != self.ID_UKLADU:
            raise OSError("pod adresem {} nie ma ADXL345".format(hex(adres)))
        self._zapisz(self._FORMAT_DANYCH, self._PELNA_ROZDZIELCZOSC)
        self._zapisz(self._CZESTOTLIWOSC, self._100HZ)
        self._zapisz(self._ZASILANIE, self._POMIAR)

    def odczytaj(self):
        surowe = struct.unpack("<hhh", self._czytaj(self._DANE, 6))
        return tuple(v * self._G_NA_JEDNOSTKE for v in surowe)

    def _zapisz(self, rejestr, wartosc):
        self.i2c.writeto_mem(self.adres, rejestr, bytes([wartosc]))

    def _czytaj(self, rejestr, ile):
        return self.i2c.readfrom_mem(self.adres, rejestr, ile)

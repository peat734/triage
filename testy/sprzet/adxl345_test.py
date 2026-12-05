import time

from machine import I2C, Pin

import config
from czujniki.adxl345 import ADXL345

i2c = I2C(0, sda=Pin(config.I2C_SDA), scl=Pin(config.I2C_SCL), freq=400000)
print("Adresy I2C:", [hex(a) for a in i2c.scan()])

akcelerometr = ADXL345(i2c)
print("ADXL345 OK")

while True:
    print("x={:+.3f}  y={:+.3f}  z={:+.3f}  [g]".format(*akcelerometr.odczytaj()))
    time.sleep_ms(200)

"""PPHB – eine Messung ansehen: gemessenes und erwartetes Kreiselmoment, Gimbal, Drehzahl.

pip install pandas matplotlib
python plot.py messung_20261208_101500.csv
"""
import sys

import matplotlib.pyplot as plt
import pandas as pd

df = pd.read_csv(sys.argv[1])
t = (df.t_ms - df.t_ms.iloc[0]) / 1000

fig, ax = plt.subplots(3, 1, sharex=True, figsize=(10, 8))
ax[0].plot(t, df.T_meas, label="T gemessen (Wägezelle)")
ax[0].plot(t, df.T_exp, label="T erwartet (J·ω·δ̇·cos δ)")
ax[0].set_ylabel("Moment [N·m]")
ax[1].plot(t, df.d_set, label="Sollwert")
ax[1].plot(t, df.d1, label="vorne")
ax[1].plot(t, df.d2, label="hinten")
ax[1].set_ylabel("Gimbal [°]")
ax[2].plot(t, df.rpm1, label="vorne")
ax[2].plot(t, df.rpm2, label="hinten")
ax[2].set_ylabel("Drehzahl [1/min]")
ax[2].set_xlabel("Zeit [s]")
for a in ax:
    a.grid(True)
    a.legend(loc="upper right")
plt.tight_layout()
plt.show()

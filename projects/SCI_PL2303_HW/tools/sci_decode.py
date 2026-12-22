"""從示波器 CSV 解出 SCI 位元組（9600 bps、8N1），並計算位元時間。只需要 Python 3。

用法: python sci_decode.py <csv> [起點微秒]
  起點：從這個時間之後才開始找起始位元。紀錄從位元組中間開始時必須給，否則會解錯。
"""
import csv
import sys

BIT = 1302 * 8 / 100e6   # 理論位元時間 104.16 us（除數 1301、時脈 100 MHz）
TH = 1.65                # 高低電位的分界（V）

t, v = [], []
with open(sys.argv[1], encoding='utf-8-sig') as f:
    for row in list(csv.reader(f))[1:]:
        t.append(float(row[0])); v.append(float(row[1]))
after = float(sys.argv[2]) * 1e-6 if len(sys.argv) > 2 else t[0] - 1
dt = (t[-1] - t[0]) / (len(t) - 1)

edges = []   # (時間, 是否上升)
for i in range(len(v) - 1):
    if (v[i] > TH) != (v[i + 1] > TH):
        edges.append((t[i] + (TH - v[i]) * (t[i + 1] - t[i]) / (v[i + 1] - v[i]), v[i + 1] > TH))

got = []
for x, rise in edges:
    if rise or x < after:
        continue
    if x + 9.6 * BIT > t[-1]:
        break
    # 每個位元取正中央的電位
    bits = [int(v[round((x + (n + .5) * BIT - t[0]) / dt)] > TH) for n in range(10)]
    byte = sum(b << i for i, b in enumerate(bits[1:9]))
    last = max((e for e, r in edges if r and x < e < x + 9.5 * BIT), default=None)
    ok = bits[0] == 0 and bits[9] == 1 and last is not None
    s = ''.join(map(str, bits))
    msg = f'起點 {x*1e6:9.2f} us  位元 {s[0]}-{s[1:9]}-{s[9]}  0x{byte:02X}  {chr(byte) if 32 <= byte < 127 else "."}'
    if ok:
        bt = (last - x) / round((last - x) / BIT)
        msg += f'  位元時間 {bt*1e6:.2f} us（誤差 {(bt/BIT-1)*100:+.2f} %）'
    print(msg if ok else msg + '  停止位元不對')
    got.append(f'{byte:02X}')
    after = x + 9.5 * BIT

print('位元組：', ' '.join(got) if got else '沒有完整的位元組')
hi = [a for a in v if a > TH]; lo = [a for a in v if a <= TH]
if hi: print(f'高電位 {min(hi):.2f} 到 {max(hi):.2f} V')
if lo: print(f'低電位 {min(lo):.2f} 到 {max(lo):.2f} V')

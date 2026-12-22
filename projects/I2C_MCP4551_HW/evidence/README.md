# 量測數據說明

CSV 與 PNG 都是示波器匯出檔的逐位元組副本，只有本頁說明是後來寫的。三個資料夾：

| 資料夾 | 來源 |
| --- | --- |
| [run1_write_restore](run1_write_restore) | 第一次實驗：讀原值、寫 `0040`、讀回、復原 `0080`、再讀回 |
| [run1_timing](run1_timing) | 第一次實驗：寫入前的唯讀時序量測 |
| [run2_readonly](run2_readonly) | 第二次實驗：唯讀部分。寫入部分尚未做，沒有檔案 |

## 通道

| 檔名代號 | 通道 | 量測位置 |
| --- | --- | --- |
| SCL | CH1 | J1.9（GPIO37）＝晶片第 2 腳 |
| SDA | CH2 | J1.10（GPIO35）＝晶片第 3 腳 |
| P0W | CH3 | 晶片第 6 腳，電位器分壓點 |

## CSV 格式

每檔 2500 點、兩欄：`time_s` 秒，`volt_V` 伏特，已換算 10× 探棒。時間 0 是觸發點。同名不同代號的 CSV 來自同一次觸發，時間軸可直接疊合。

## run1_write_restore

| 檔名開頭 | 內容 |
| --- | --- |
| `e6_preflight_first_read` | 寫入前讀回 `0080`（兩次讀取的第一次） |
| `e1_write0040` | 寫 `0040`。`_full` 是 100 µs/div，`_zoom50us` 是同一筆記錄放大。寫入只做一次，因此保留當時的點狀顯示截圖 |
| `e2_first_readback` | 寫入後第一次讀回 `0040`，含 P0W，點狀顯示 |
| `e2_readback0040` | 之後再讀一次 `0040`，連線顯示，較清楚 |
| `e3_readback0040_a`、`e4_readback0040_b` | 與 `e2_readback0040` 同一筆記錄的前半、後半放大 |
| `e6_restore0080` | 復原 `0080` |
| `e6_restore_check` | 復原後讀回 `0080` |

## run1_timing

| 檔名開頭 | 內容 |
| --- | --- |
| `e5_full_100us` | 讀 00h 的完整波形 |
| `e5_seg1`～`e5_seg5` | 10 µs/div 五段，由起始訊號算起約 −10～90、90～190、190～290、290～390、390～490 µs，來自五次讀取 |
| `e5_SCL_rise`、`e5_SCL_fall`、`e5_SDA_rise`、`e5_SDA_fall` | 單一邊緣，100 ns/div |
| `e5_cursor_*` | 儀器游標截圖與該次的 CSV |

`e5_cursor_SCL_rise.png` 的 Cursor 2 標示 3.04 V，但該處波形約 2.2 V，原因未明，所以只採用時間差 304 ns。`e5_cursor_SCL_high.png` 底部的 Printing 字樣不影響讀值。

## run2_readonly

| 檔名開頭 | 內容 |
| --- | --- |
| `01_read_before_full` | 讀 00h 得 `0080` 的完整波形，三個通道 |
| `02_timing_seg1`～`seg5` | 10 µs/div 五段，範圍同上，來自五次讀取 |
| `03_edge_*` | 四個單一邊緣，100 ns/div，來自四次讀取 |

## 自行驗算

需要 Python 3，不需其他套件。在本目錄執行：

```
python ../tools/i2c_decode.py run1_write_restore/e1_write0040_SCL.csv run1_write_restore/e1_write0040_SDA.csv
python ../tools/i2c_decode.py run2_readonly/01_read_before_full_SCL_CH1.csv run2_readonly/01_read_before_full_SDA_CH2.csv
```

第一個應解出 `S 5C A 00 A 40 A P`，第二個應解出 `S 5C A 0C A Sr 5D A 00 A 80 NA P`。

位元組內容請用完整波形解碼。`e5_seg*` 與 `02_timing_seg*` 有些從位元組中間開始，單獨解碼會得到錯誤的位元組，只用來算時序。反過來，完整波形的取樣間隔是 0.4 µs，不適合算時序。

截圖上的時鐘比實際時間慢約 4 到 5 分鐘。

## 未公開的內容

簡報、課程講義、錄音、內部規格與交接紀錄、編譯產物，以及排錯期間的示波器截圖都留在來源目錄。

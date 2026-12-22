# DIGP — Lộ trình du lịch chi phí thấp nhất

Đồ án môn Toán rời rạc và Lý thuyết đồ thị.

## Hệ thống làm gì

Du khách chọn **điểm xuất phát**, **điểm kết thúc** và tối đa **5 địa điểm muốn ghé**
(thứ tự ghé tùy ý). Chương trình tìm lộ trình có **tổng tiền di chuyển ít nhất**,
in ra từng chặng, dãy địa điểm đi qua và tổng chi phí (VND).

- Dữ liệu mặc định: mạng 24 địa điểm, 53 tuyến tại TP. Hồ Chí Minh (`data/dataset.csv`,
  giá tính bằng nghìn đồng).
- Thuật toán: Dijkstra tìm chi phí rẻ nhất giữa các điểm, sau đó thử mọi thứ tự ghé
  (hoán vị) và chọn thứ tự rẻ nhất.
- Chạy trong **console** (menu tiếng Việt) và có **cửa sổ đồ họa graphics.h**: vẽ đồ thị,
  chọn điểm bằng chuột, minh họa từng bước thuật toán.

## Cách chạy

Yêu cầu: Windows có `g++` hỗ trợ C++17 (MSYS2 / MinGW-w64) trong PATH.

**1. Biên dịch** (tại thư mục gốc của dự án):

```bat
build.bat
```

**2. Chạy chương trình:**

```bat
build\route.exe
```

Menu console:

| Phím | Chức năng |
|---|---|
| 1 | Chọn tệp dữ liệu |
| 2 | Xem danh sách địa điểm |
| 3 | Tìm lộ trình (nhập điểm đầu, điểm cuối, các điểm ghé, ví dụ `DA`, `BHH`, `SG NB`) |
| 4 | Mở giao diện đồ họa (chọn mọi chức năng bằng chuột) |
| 5 | Minh họa thuật toán cho lộ trình vừa tìm ở mục 3 |
| 0 | Thoát |

**3. Giao diện đồ họa** (mục 4, hoặc mở thẳng):

```bat
build\route.exe --gui
```

- Thanh nút: **Dữ liệu** · **Địa điểm** · **Tìm lộ trình** · **Minh họa** · **Đặt lại** · **Thoát**.
- Tìm lộ trình: bấm vào đỉnh lần 1 = điểm bắt đầu, lần 2 = điểm đích, các lần sau = điểm
  ghé (tối đa 5), rồi bấm **Tính lộ trình**.
- Minh họa: dùng nút **◀ Trước / Tiếp ▶ / Bỏ qua** (hoặc Space/Enter/Esc).
- Phím **R** đặt lại, **Esc** hoặc đóng cửa sổ để về console.

**4. Chạy nhanh bằng một dòng lệnh** (không qua menu):

```bat
build\route.exe --edges data\dataset.csv --from DA --to BHH --via SG,NB
```

Kết quả: `DA → LX → HB → BT → SG → TM → NB → TT → BHH`, tổng **76.000 đồng**.
Thêm `--trace` để in bảng từng bước Dijkstra, ma trận chi phí và các hoán vị.

> Trên Linux: `bash build.sh` rồi `./build/route` (chỉ có bản console, không có đồ họa).

# DIGP — Lộ trình du lịch chi phí thấp nhất

DIGP là chương trình C++17 tìm hành trình có chi phí thấp nhất trên đồ thị vô
hướng của các địa điểm du lịch. Người dùng chọn điểm đầu, điểm cuối và tối đa
5 địa điểm bắt buộc phải đi qua. Chương trình có giao diện dòng lệnh, trình đơn
console tiếng Việt và minh họa đồ họa trên Windows.

Các thư mục chính là `include/`, `src/`, `data/`, `tests/`, `bench/`, `gfx/` và
`build/` (chứa tệp sinh ra, không đưa vào Git).

## Biên dịch

Yêu cầu `g++` hỗ trợ C++17. Trên Windows:

```bat
build.bat
```

Trong Linux hoặc MSYS2/Git Bash:

```sh
bash build.sh
```

`Makefile` dành cho Linux/MSYS `make` và chỉ xây dựng phiên bản console, không
biên dịch giao diện đồ họa Win32:

```sh
make
```

Các script cũng tạo bộ kiểm thử và benchmark. Chương trình chính nằm tại
`build\route.exe` trên Windows và `./build/route` trên các hệ khác.

## Sử dụng

Không truyền tham số để mở trình đơn tương tác:

```bat
build\route.exe
```

```sh
./build/route
```

Chế độ dòng lệnh dùng `--edges`, tùy chọn `--nodes`, hai mã `--from`/`--to`,
danh sách `--via` phân cách bằng dấu phẩy và tùy chọn `--trace`:

```bat
build\route.exe --edges data\fig1_edges.csv --nodes data\fig1_nodes.csv --from A --to D --via B,C --trace
```

```sh
./build/route --edges data/dataset.csv --from DA --to BHH --via SG,NB
```

Trên bản Windows đồ họa, `--snapshot TỆP.bmp` ghi ảnh BMP. `--snapshot-view`
chọn một trong `route`, `dijkstra`, `perm`, `matrix` (mặc định `route`):

```bat
set DIGP_GFX_HIDDEN=1
build\route.exe --edges data\dataset.csv --from DA --to BHH --via SG,NB --snapshot build\route.bmp --snapshot-view route
```

`--help` có thể đặt ở bất kỳ vị trí nào. Chương trình trả mã `0` khi tìm được
lộ trình, `1` khi không có lộ trình và `2` khi tham số, dữ liệu hoặc việc ghi
ảnh không hợp lệ.

## Đồ họa

Trên Windows, `build.bat` và `build.sh` trong MSYS2/Git Bash biên dịch
`gfx/graphics_gdi.cpp`, một tập con API WinBGIm dùng Win32 GDI và chữ UTF-8.
Mục 4 của trình đơn cho phép chọn lộ trình bằng chuột; mục 5 minh họa Dijkstra,
ma trận khoảng cách, hoán vị điểm ghé và lộ trình cuối. Nhấn Space hoặc Enter để
tiếp tục, Esc để dừng phần minh họa, hoặc đóng cửa sổ để trở về console.

## Dữ liệu

Hai dạng CSV cạnh được hỗ trợ:

- `u,v,cost_vnd`: chi phí VND, dùng cùng tệp nút `id,name,x,y` qua
  `load_graph(nodes_csv, edges_csv)`.
- `source,target,weight`: `weight` tính theo nghìn VND và được nhân 1000 khi
  nạp. Có thể dùng riêng qua `load_edges_only(edges_csv)`; mã được tạo theo thứ
  tự xuất hiện và tọa độ được tự động bố trí.

Chi phí mỗi cạnh không được vượt quá 1.000.000.000.000 VND. `data/dataset.csv`
là bộ dữ liệu chính dạng chỉ-cạnh, gồm 24 địa điểm và 53 cạnh vô hướng.

## Kiểm thử

Trên Windows:

```bat
build.bat
build\tests.exe
```

Trên Linux/MSYS:

```sh
bash build.sh
./build/tests
```

Với Make có thể dùng `make tests`. Chạy từ thư mục gốc để kiểm thử tìm thấy dữ
liệu trong `data/`. GitHub Actions xây dựng và kiểm tra trên Linux và Windows.

## Đối chứng độc lập

`tests/test_crosscheck.cpp` đối chứng `plan()` bằng Bellman–Ford trên trạng thái
`(v, M)`, không dùng Dijkstra hay phép liệt kê hoán vị của bộ lập lộ trình. Bộ
đối chứng dùng LCG seed `23110016`, gồm 120 đồ thị ngẫu nhiên 6 đỉnh, 200 truy
vấn trên `data/dataset.csv` và 50 đồ thị 8 đỉnh với tối đa 5 điểm bắt buộc.

## Benchmark

Các script tạo `build\bench.exe` trên Windows hoặc `./build/bench` trên các hệ
khác. Chạy từ thư mục gốc:

```bat
build\bench.exe --csv build\bench_windows.csv
```

```sh
./build/bench --csv build/bench_linux.csv
```

Benchmark in Markdown, ghi CSV, làm nóng 20 lần rồi lấy trung vị của 11 batch,
mỗi batch 100 lần gọi `plan()`. CI lưu kết quả dưới dạng artifact.

## Quy ước code

Dự án dùng C++17, mã C++ khai báo `using namespace std;`, thông báo hiển thị
bằng tiếng Việt và có thể biên dịch trực tiếp bằng các script đi kèm.

## Quy trình nhánh

Mỗi thay đổi được phát triển trên nhánh `feature/*`, sau đó tạo yêu cầu gộp vào
`chuduc` để review. Không push trực tiếp lên `main`.

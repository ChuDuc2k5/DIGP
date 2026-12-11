# DIGP — Lộ trình du lịch chi phí thấp nhất

## Quy ước code

Dự án dùng C++17, mọi mã C++ khai báo `using namespace std;`, thông báo hiển thị
bằng tiếng Việt và có thể biên dịch trực tiếp bằng các script đi kèm, không yêu cầu
cài đặt `make`.

## Dữ liệu đầu vào

Chương trình hỗ trợ hai dạng dữ liệu cạnh CSV:

- `u,v,cost_vnd`: chi phí được ghi trực tiếp bằng VND; dùng cùng tệp nút có
  tiêu đề `id,name,x,y` qua `load_graph(nodes_csv, edges_csv)`.
- `source,target,weight`: `weight` là số nghìn VND và được nhân với 1000 khi
  nạp. Dạng này dùng được với `load_graph`, hoặc dùng riêng qua
  `load_edges_only(edges_csv)`; khi đó mã địa điểm được tạo theo thứ tự xuất
  hiện đầu tiên, tên bằng mã và tọa độ được tự động bố trí.

Tệp `data/dataset.csv` là bộ dữ liệu chính dạng chỉ-cạnh, gồm 24 địa điểm và
53 cạnh vô hướng. Có thể nạp trực tiếp bằng `load_edges_only` để vẽ đồ thị.

DIGP là chương trình C++17 tìm hành trình có chi phí thấp nhất trên đồ thị vô
hướng của các địa điểm du lịch. Người dùng chọn điểm đầu, điểm cuối và tối đa
5 địa điểm bắt buộc phải đi qua. Chương trình có giao diện dòng lệnh không tương
tác và một trình đơn console bằng tiếng Việt.

## Cấu trúc thư mục

- `include/`: các khai báo kiểu dữ liệu và giao diện của đồ thị, Dijkstra, bộ lập lộ trình.
- `src/`: mã nguồn C++ và điểm vào chương trình.
- `data/`: dữ liệu CSV mẫu của Hình 1.
- `tests/`: mã kiểm thử.
- `bench/`: mã đo hiệu năng.
- `web/`: giao diện web cục bộ.
- `third_party/`: thư viện bên thứ ba.
- `build/`: tệp sinh ra khi biên dịch (không đưa vào Git).

## Biên dịch

Yêu cầu trình biên dịch `g++` hỗ trợ C++17. Từ thư mục gốc của dự án, dùng một
trong các cách sau:

```bat
build.bat
```

Trong Git Bash hoặc Linux:

```sh
bash build.sh
```

Nếu máy đã cài `make`:

```sh
make
```

Chương trình được tạo tại `build/route.exe` trên Windows hoặc `build/route`
trong Git Bash/Linux. Các lệnh trên cũng biên dịch bộ kiểm thử thành
`build/tests.exe` hoặc `build/tests`.

## Sử dụng

Không truyền tham số để mở trình đơn tương tác:

```sh
./build/route
```

Ở chế độ không tương tác, `--edges` chỉ định tệp cạnh, `--nodes` là tệp địa điểm
tùy chọn, `--from` và `--to` là hai đầu lộ trình. Các mã sau `--via` được phân
cách bằng dấu phẩy; thêm `--trace` để in các bảng Dijkstra, ma trận khoảng cách
và hoán vị điểm ghé.

```sh
./build/route --edges data/fig1_edges.csv --nodes data/fig1_nodes.csv \
  --from A --to D --via B,C --trace

./build/route --edges data/dataset.csv --from DA --to BHH --via SG,NB
```

Trên Windows, thay `./build/route` bằng `build\route.exe`. Dùng
`build\route.exe --help` để xem cú pháp ngắn gọn. Chương trình trả mã `0` khi
tìm thấy lộ trình, `1` khi không có lộ trình và `2` khi tham số hoặc dữ liệu đầu
vào không hợp lệ.

## Kiểm thử

Từ thư mục gốc của dự án, biên dịch và chạy bộ kiểm thử trên Windows:

```bat
build.bat
build\tests.exe
```

Trong Git Bash hoặc Linux:

```sh
bash build.sh
./build/tests
```

Với Make, có thể chỉ biên dịch bộ kiểm thử bằng `make tests`. Luôn chạy bộ kiểm
thử với thư mục gốc của dự án làm thư mục làm việc để các bài kiểm thử tìm thấy
dữ liệu trong `data/`. GitHub Actions tự động biên dịch và chạy bộ kiểm thử trên
Linux và Windows sau mỗi lần push, đồng thời kiểm tra mọi pull request.

## Thực nghiệm

Các lệnh biên dịch ở trên cũng tạo chương trình đo hiệu năng tại `build/bench`
(Linux/Git Bash) hoặc `build\bench.exe` (Windows). Chạy benchmark từ thư mục gốc
để chương trình đọc được dữ liệu và chỉ định tệp CSV đầu ra:

```sh
./build/bench --csv build/bench_linux.csv
```

Trên Windows:

```bat
build\bench.exe --csv build\bench_windows.csv
```

Chương trình in bảng Markdown ra màn hình và ghi cùng kết quả vào CSV. Mỗi cấu
hình được làm nóng 20 lần, sau đó đo 11 batch, mỗi batch 100 lần gọi `plan()`;
giá trị báo cáo là trung vị của 11 thời gian trung bình theo micro giây. CI chạy
benchmark trên cả Linux và Windows rồi lưu bảng Markdown cùng CSV dưới dạng
artifact `benchmark-<os>`.

## Quy trình nhánh

Mỗi thay đổi được phát triển trên một nhánh `feature/*`. Khi hoàn tất, tạo yêu
cầu gộp nhánh vào `chuduc` để review. Không push trực tiếp lên nhánh `main`.

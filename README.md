# DIGP — Lộ trình du lịch chi phí thấp nhất

DIGP là chương trình C++17 tìm hành trình có chi phí thấp nhất trên đồ thị vô
hướng của các địa điểm du lịch. Người dùng chọn điểm đầu, điểm cuối và tối đa
5 địa điểm bắt buộc phải đi qua. Phiên bản hiện tại chỉ cung cấp bộ khung dự án;
thuật toán, CLI hoàn chỉnh và giao diện web sẽ được bổ sung ở các bước sau.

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
trong Git Bash/Linux.

## Quy trình nhánh

Mỗi thay đổi được phát triển trên một nhánh `feature/*`. Khi hoàn tất, tạo yêu
cầu gộp nhánh vào `chuduc` để review. Không push trực tiếp lên nhánh `main`.

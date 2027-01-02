<p align="center"><img src="icon/large.svg" width="112" alt="Biểu tượng PhinKey"></p>

<h1 align="center">PhinKey</h1>

<p align="center">Bộ gõ tiếng Việt gọn nhẹ cho macOS và Windows, hỗ trợ Telex và VNI.</p>

<p align="center"><sub>A Vietnamese keyboard for macOS and Windows. Its menus are in Vietnamese only.</sub></p>

## Có gì hay?

- **Nhớ Việt/Anh từng ứng dụng:** chỗ này tiếng Anh, chỗ kia tiếng Việt, không phải đổi qua lại.
- **Ít sửa nhầm tiếng Anh:** từ không phải tiếng Việt thì trả lại đúng như bạn gõ.
- **Liền mạch giữa Mac và Windows:** cùng menu, cùng cửa sổ cài đặt. Xuất cài đặt ở máy này, nhập vào máy kia, kèm cả bảng gõ tắt.
- **Gõ tắt:** nhập được file gõ tắt của EVKey, UniKey.
- **Chuyển Việt/Anh:** bấm Ctrl+Shift hoặc biểu tượng PhinKey.
- **Riêng tư:** không ghi lại nội dung bạn gõ; chỉ kết nối mạng để kiểm tra và tải bản mới.
- **Cập nhật:** chọn "Kiểm tra bản mới" trong menu, hoặc bật "Tự kiểm tra bản mới" để kiểm tra mỗi ngày một lần (mặc định tắt). Có bản mới thì biểu tượng hiện một chấm nhỏ. Tải xong, bấm "Khởi động lại" để dùng ngay.
- **Biểu tượng theo ý bạn:** chọn kiểu có sẵn, gõ chữ, hoặc dùng ảnh của riêng bạn (kể cả SVG).

<p align="center"><img src="docs/images/icons.png" width="561" alt="Vài biểu tượng mẫu trên thanh sáng và thanh tối"></p>

## Nhẹ hết mức có thể

- **Chỉ dùng thứ đang cần:** đóng cửa sổ cài đặt là giải phóng hết bộ nhớ của cửa sổ đó.
- **Native trên từng hệ điều hành:** không nhúng trình duyệt.
- **Windows có hai bản, gõ như nhau:** không cần cửa sổ cài đặt thì chọn bản Lite.

| Bản cho Windows | Dung lượng | Chỉnh cài đặt |
| --- | --- | --- |
| `PhinKey.exe` | 21,4 MB | trong cửa sổ riêng và trong menu |
| `PhinKeyLite.exe` | 2,9 MB | trong menu |

## Dùng thử

**macOS 13 trở lên.** Cài bằng [Homebrew](https://brew.sh):

```sh
brew install --cask phinbits/tap/phinkey
```

Hoặc tải [PhinKey.dmg](https://github.com/phinbits/phinkey/releases/latest/download/PhinKey.dmg) (cho cả chip Apple và Intel) rồi kéo PhinKey vào Applications.

PhinKey chưa được Apple chứng thực nên macOS sẽ chặn lần mở đầu tiên. Vào **Cài đặt hệ thống → Quyền riêng tư & Bảo mật** (System Settings → Privacy & Security), bấm **Vẫn mở** (Open Anyway). Sau đó cấp quyền **Trợ năng** khi được hỏi, để PhinKey đọc phím bạn bấm và gõ chữ.

**Windows 10 trở lên.** Tải [PhinKey.exe](https://github.com/phinbits/phinkey/releases/latest/download/PhinKey.exe) rồi chạy. Muốn nhẹ nhất thì tải [PhinKeyLite.exe](https://github.com/phinbits/phinkey/releases/latest/download/PhinKeyLite.exe), bản không có cửa sổ cài đặt. Nếu Windows báo đã bảo vệ máy tính của bạn, bấm **Thông tin thêm** (More info), rồi **Vẫn chạy** (Run anyway).

<details>
<summary>Tự build trên máy Mac</summary>

Cài [Rust](https://rustup.rs) và Xcode Command Line Tools rồi chạy:

```sh
macos/build.sh      # tạo build/PhinKey.app
```

Bản cho Windows cần thêm MinGW-w64:

```sh
rustup target add x86_64-pc-windows-gnu
windows/build.sh    # tạo PhinKey.exe và PhinKeyLite.exe trong build/windows
```

</details>

## Khi gõ không như ý

- **Lặp hoặc mất chữ:** tắt các bộ gõ khác. Nếu chỉ lỗi ở một ứng dụng, vào menu đổi "Cách ghi chữ" của ứng dụng đó.
- **Không gõ được trong một ứng dụng Windows:** có thể ứng dụng đang chạy quyền quản trị. Vào menu PhinKey, chọn "Chạy lại với quyền quản trị".

## Giấy phép

[MIT](LICENSE). Made by Nguyen Tran (Dan), [@dandehoon](https://github.com/dandehoon).

Tiếng Việt muôn năm!

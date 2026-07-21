# AppBoot — Tài liệu tham khảo (Reference)

## 1. Tổng quan sản phẩm

`AppBoot` là một hệ thống **Bootloader + 2 Application** cho vi điều khiển **STM32F411VETx** (ARM Cortex‑M4, Flash 512KB, RAM 128KB), build bằng STM32CubeIDE/HAL.

Ý tưởng sản phẩm: khi board khởi động, **BootApp** (bootloader) sẽ chạy trước, đọc trạng thái một nút nhấn, rồi **nhảy (jump)** sang một trong hai firmware ứng dụng đã được nạp sẵn trong Flash — **App1** hoặc **App2** — mà không cần lập trình lại chip. Đây là mô hình bootloader tối giản, thường dùng để minh họa cơ chế "multi-image / dual-bank selectable boot" trước khi mở rộng thành bootloader OTA/firmware-update thực thụ.

| Thành phần | Vai trò | Vùng Flash |
|---|---|---|
| `BootApp` | Bootloader: đọc nút nhấn → chọn ảnh App1/App2 → nhảy sang | `0x0800 0000` – `0x0800 3FFF` (16KB) |
| `App/App1` | Ứng dụng 1 (nháy LED0 – PD12) | `0x0800 4000` – … (bắt đầu offset 16KB) |
| `App/App2` | Ứng dụng 2 (nháy LED1 – PD13) | `0x0800 8000` – … (bắt đầu offset 32KB) |

## 2. Input / Output của hệ thống

**Input:**
- **Nút nhấn (button)** trên chân **PA0** — đọc 1 lần duy nhất tại thời điểm reset, trong `BootApp`. Đây là input **quyết định** (chọn App1 hay App2 sẽ chạy).
  - Cấu hình: `GPIOA_MODER` bit 0:1 = `00` (Input mode), `GPIOA_PUPDR` bit 0:1 = `00` (No pull-up/pull-down) — chân đang **floating**, giá trị đọc phụ thuộc mạch ngoài (không có điện trở kéo nội).
- Không có input runtime nào khác (không UART, không CAN, không USB) — bootloader này **không** phải bootloader update-firmware qua giao tiếp, chỉ là "boot selector" tĩnh dựa trên GPIO.

**Output:**
- **LED PD12–PD15** (push-pull, GPIOD) — dùng để báo hiệu ứng dụng nào đang chạy:
  - `App1`: nháy `LED_0` (PD12) chu kỳ 500ms/500ms.
  - `App2`: nháy `lED_1` (PD13) chu kỳ 500ms/500ms — *(tên `lED_1` bị gõ nhầm chữ thường `l`, xem mục 7 - Ghi chú/Bug)*.
- Không có output nào khác (không log UART, không giao tiếp ngoài).

Về bản chất, **input duy nhất là trạng thái mức logic tại PA0 lúc reset**, và **output quan sát được là LED nào nháy**, gián tiếp cho biết bootloader đã chọn App1 hay App2.

## 3. Cấu trúc thư mục

```
AppBoot/
├── BootApp/                # Bootloader — build ra ảnh nạp tại 0x08000000
│   ├── Core/Src/main.c     # Logic chọn app + nhảy sang app
│   ├── Core/Startup/startup_stm32f411vetx.s
│   ├── STM32F411VETX_FLASH.ld   # FLASH origin=0x08000000, LENGTH=16K
│   └── STM32F411VETX_RAM.ld     # Bản debug chạy toàn bộ trong RAM
├── App/App1/                # App1 — build ra ảnh nạp tại 0x08004000
│   └── STM32F411VETX_FLASH.ld   # FLASH origin=0x08004000, LENGTH=512K
└── App/App2/                # App2 — build ra ảnh nạp tại 0x08008000
    └── STM32F411VETX_FLASH.ld   # FLASH origin=0x08008000, LENGTH=16K
```

Cả 3 project đều là project STM32CubeIDE độc lập (mỗi cái có `.ioc`, `Drivers/`, `Core/`, `Debug/` riêng) nhưng **chia sẻ chung 1 vùng Flash vật lý** — điều làm nên cơ chế bootloader là cách **linker script định vị FLASH origin khác nhau** cho từng project.

## 4. Bản đồ bộ nhớ (Memory Map) — mấu chốt của cơ chế boot

STM32F411VETx: Flash bắt đầu tại `0x0800 0000`, RAM (SRAM) bắt đầu tại `0x2000 0000`, 128KB.

```
0x0800 0000 ┌────────────────────────────┐
            │  BootApp                    │  16 KB  (FLASH.ld: ORIGIN=0x08000000, LENGTH=16K)
0x0800 4000 ├────────────────────────────┤
            │  App1                       │  chiếm hết phần còn lại theo LENGTH khai báo (512K, nhưng
            │  (isr_vector tại 0x08004000)│   thực tế app cần tự giới hạn nếu muốn chừa chỗ cho App2)
0x0800 8000 ├────────────────────────────┤
            │  App2                       │  16 KB  (FLASH.ld: ORIGIN=0x08008000, LENGTH=16K)
            │  (isr_vector tại 0x08008000)│
            └────────────────────────────┘
```

> ⚠️ Lưu ý: `App1/STM32F411VETX_FLASH.ld` khai báo `LENGTH=512K` bắt đầu từ `0x08004000` — về lý thuyết vùng này **chồng lấn (overlap)** với vùng App2 (`0x08008000`). Trong thực tế App1 hiện tại rất nhỏ (vài trăm byte) nên không tràn tới, nhưng linker sẽ **không cảnh báo** nếu App1 phình to và ghi đè lên vùng App2. Đây là điểm cần sửa nếu mở rộng dự án (nên giới hạn `LENGTH=16K` cho App1 giống App2, hoặc dùng linker script kiểm tra kích thước).

Mỗi vùng 16KB tương ứng với **1 sector xoá Flash** nhỏ nhất trên STM32F4 series (sector 0 = 16KB tại `0x08000000`, sector 1 = 16KB tại `0x08004000`, sector 2 = 16KB tại `0x08008000`...) — cách chia này rất hợp lý cho bootloader vì có thể xoá/ghi lại từng App mà **không đụng tới sector chứa Bootloader hoặc App còn lại**.

## 5. Cơ chế boot chi tiết (Boot flow)

### 5.1 Reset và Vector Table — kiến thức nền

Trên ARM Cortex‑M, khi reset xảy ra, CPU tự động:
1. Đọc **word đầu tiên** tại địa chỉchỉ định bởi thanh ghi `VTOR` (Vector Table Offset Register, mặc định = `0x00000000` → alias tới Flash `0x08000000`) → nạp vào **Main Stack Pointer (MSP)**.
2. Đọc **word thứ hai** (offset +4) → đây là địa chỉ hàm `Reset_Handler` → nhảy tới đó (nạp vào PC).

Xem `startup_stm32f411vetx.s` dòng 126-128:
```asm
g_pfnVectors:
  .word  _estack        ; [offset +0] giá trị nạp cho SP
  .word  Reset_Handler   ; [offset +4] địa chỉ hàm Reset_Handler
  .word  NMI_Handler
  ...
```
→ **Đây chính là lý do bootloader dùng offset `+4`** khi tính địa chỉ nhảy sang app (xem 5.2).

`Reset_Handler` sau đó: copy `.data` từ Flash sang RAM, xoá `.bss`, gọi `SystemInit()`, `__libc_init_array()`, rồi gọi `main()`.

### 5.2 Logic trong `BootApp/Core/Src/main.c`

```c
int main()
{
    Leds_init();
    button_init();
    system_tick_init();

    uint32_t* reset_handler_address;
    void (*reset_handler_func)();

    if (button_get_state() == 1)
        reset_handler_address = 0x08004004;   // App1: vector[1] tại vùng App1
    else
        reset_handler_address = 0x08008004;   // App2: vector[1] tại vùng App2

    reset_handler_func = *reset_handler_address; // đọc giá trị (địa chỉ Reset_Handler thật) tại đó
    reset_handler_func();                        // nhảy vào Reset_Handler của App tương ứng
}
```

Giải thích từng bước:
- `0x08004004` = `ORIGIN(FLASH của App1)` + `0x4` → đây là **địa chỉ chứa con trỏ tới `Reset_Handler` của App1** (word thứ 2 trong vector table của App1), **không phải bản thân địa chỉ code**.
- `reset_handler_func = *reset_handler_address;` → dereference con trỏ đó để lấy **giá trị thật** (địa chỉ hàm `Reset_Handler` của App1/App2), gán vào con trỏ hàm.
- `reset_handler_func();` → gọi hàm đó → CPU nhảy thẳng vào `Reset_Handler` của app được chọn, app đó tự chạy phần init của nó (copy `.data`, xoá `.bss`, gọi `SystemInit`, `main`...).

### 5.3 Điểm còn thiếu so với một bootloader "chuẩn" (quan trọng để hiểu rõ giới hạn)

1. **Không set lại `SCB->VTOR`** trước khi nhảy sang app. Sau khi CPU đã chạy `BootApp`, `VTOR` mặc định vẫn trỏ về `0x08000000` (vector table của bootloader). App1/App2 build ra **không định nghĩa** `USER_VECT_TAB_ADDRESS` trong `system_stm32f4xx.c` (dòng bị comment: `/* #define USER_VECT_TAB_ADDRESS */`) nên chúng **không tự set VTOR** khi khởi động.
   → Hậu quả thực tế: Reset_Handler và code `main()` của App1/App2 chạy bình thường (vì nhánh nhảy trực tiếp bằng con trỏ hàm, không qua cơ chế exception), **nhưng nếu có ngắt xảy ra** (ví dụ SysTick, dùng bởi `system_tick_init()`/`Custom_delay()` trong cả App1 và App2!), CPU sẽ tra cứu vector table tại `0x08000000` (của BootApp) thay vì vector table thật của App1/App2 → gọi nhầm `SysTick_Handler` của BootApp (hàm này set `systick_cnt` toàn cục của BootApp, không phải biến `systick_cnt` của App). Đây là **lỗi tiềm ẩn (bug)** khiến `Custom_delay()` trong App1/App2 có thể không hoạt động đúng như mong đợi khi chạy sau bootloader thật (chỉ "tình cờ" chạy đúng khi debug từng app độc lập, không qua bootloader).
   → Cách sửa chuẩn: trong `App1`/`App2`, bật `#define USER_VECT_TAB_ADDRESS` và set `VECT_TAB_OFFSET` tương ứng (`0x4000`, `0x8000`), hoặc gọi `SCB->VTOR = FLASH_BASE | 0x4000;` ngay đầu `main()`/`Reset_Handler` của app.
2. **Không có kiểm tra tính hợp lệ ảnh app** (checksum/CRC, magic number, kiểm tra `MSP` nằm trong vùng RAM hợp lệ...) trước khi nhảy — nếu vùng Flash App1/App2 trống (0xFFFFFFFF) hoặc bị lỗi, bootloader vẫn nhảy mù, dễ treo máy (HardFault do SP/PC không hợp lệ).
3. **Không tắt ngắt/reset lại ngoại vi** trước khi bàn giao cho app (không có "de-init" các peripheral mà BootApp đã bật, ví dụ SysTick, GPIOD/GPIOA clock) — app kế thừa trạng thái ngoại vi từ bootloader, có thể gây xung đột nếu app cấu hình khác.
4. Input nút nhấn **không có debounce** và cấu hình **floating** (không pull-up/pull-down) — dễ đọc nhiễu ở trạng thái không xác định.

### 5.4 Bản build RAM (`STM32F411VETX_RAM.ld`)

Mỗi project đều có thêm 1 linker script debug-only, chạy toàn bộ code (kể cả `.isr_vector`, `.text`, `.rodata`) trực tiếp trong SRAM (`ORIGIN=0x20000000`) thay vì Flash — dùng khi debug bằng công cụ nạp thẳng vào RAM (không ghi Flash, khởi động lại là mất), tiện để thử code nhanh mà không hao mòn Flash. Khác biệt với bản FLASH: mọi section (`.text`, `.rodata`, `.data`...) đều gán vào `>RAM` thay vì `>FLASH`, và không cần `_sidata`/copy từ Flash sang RAM vì code đã nằm sẵn trong RAM.

## 6. Cấu hình Clock & Systick

- `RCC` trong `.ioc`: không bật PLL, hệ thống chạy bằng **HSI nội = 16MHz** (`SYSCLKFreq = 16000000`), AHB/APB1/APB2 đều 16MHz.
- `system_tick_init()` (tự viết tay, không dùng `HAL_SYSTICK_Config`) cấu hình SysTick bằng cách ghi trực tiếp thanh ghi CPU System Timer:
  - `RVR (SysTick->LOAD) = 15999` → reload value = 16000 → với clock 16MHz, tick 1ms/lần (1kHz).
  - `CSR (SysTick->CTRL) |= (1<<0)|(1<<1)|(1<<2)` → bật ENABLE, TICKINT (báo ngắt), CLKSOURCE=processor clock (không chia 8).
  - `SysTick_Handler()` tăng biến toàn cục `systick_cnt` mỗi 1ms → `Custom_delay(mSec)` là hàm delay kiểu polling dựa vào biến đếm này (không dùng `HAL_Delay`).

## 7. Ghi chú / vấn đề nhỏ trong code hiện tại

- `typedef enum{ LED_0, lED_1, LED_2, LED_3 };` — không đặt tên kiểu (anonymous enum), và `lED_1` bị gõ nhầm hoa/thường (nên là `LED_1`) — không ảnh hưởng compile nhưng dễ gây nhầm khi đọc code.
- Truy xuất thanh ghi ngoại vi bằng **con trỏ địa chỉ tuyệt đối viết tay** (`(uint32_t*)0x40020C00...`) thay vì dùng struct `GPIOD->MODER` chuẩn của CMSIS/HAL — cách này minh hoạ rất tốt để học "thanh ghi thật nằm ở đâu", nhưng kém an toàn/khó bảo trì hơn so với dùng driver HAL sẵn có (`GPIOD->MODER`, `HAL_GPIO_Init`...).
- `int main()` không khai báo kiểu trả về `void`/tham số — chấp nhận được với GCC nhưng không chuẩn C.
- Bootloader không có cách nào "thoát" nếu cả 2 điều kiện đều không hợp lệ; luôn chọn 1 trong 2 app dựa vào đúng 1 bit của PA0.

## 8. Kiến thức Embedded/Bootloader liên quan (tóm tắt)

| Khái niệm | Giải thích ngắn |
|---|---|
| **Vector Table** | Bảng các con trỏ đặt ở đầu vùng nhớ code, word đầu = giá trị SP ban đầu, các word sau = địa chỉ các hàm xử lý ngắt/exception (Reset, NMI, HardFault, SysTick, IRQ ngoại vi...). |
| **VTOR (Vector Table Offset Register)** | Thanh ghi Cortex‑M cho phép **di dời** vị trí vector table (mặc định 0x00000000/alias Flash gốc). Bootloader multi-image **bắt buộc** phải set lại VTOR sau khi nhảy sang app nếu app dùng ngắt, nếu không CPU vẫn tra cứu vector table cũ. |
| **Reset_Handler** | Đoạn code đầu tiên chạy sau reset: set SP, copy `.data` Flash→RAM, xoá `.bss`, gọi `SystemInit()` rồi `main()`. |
| **"Jump to application"** | Kỹ thuật bootloader kinh điển: đọc SP và Reset_Handler từ vector table của app tại địa chỉ Flash xác định, set MSP, rồi nhảy (không `call`/`return`) vào Reset_Handler đó. |
| **Linker Script (.ld)** | Định nghĩa vùng nhớ (`MEMORY`) và cách sắp xếp section code/data (`SECTIONS`) vào các vùng đó. Trong dự án multi-image, mỗi ảnh (Boot/App1/App2) cần **origin Flash khác nhau** để không đè lên nhau. |
| **Flash Sector** | STM32F4 chia Flash thành các sector kích thước không đều (ở dòng này: 4×16KB, 1×64KB, các sector 128KB...). Xoá Flash luôn theo đơn vị sector — vì vậy kích thước vùng App nên là **bội số của sector** để bootloader (nếu sau này hỗ trợ update) có thể xoá/ghi từng App độc lập. |
| **.data / .bss / .isr_vector** | `.data`: biến toàn cục có giá trị khởi tạo ≠0 (lưu ở Flash, copy vào RAM lúc boot). `.bss`: biến toàn cục =0 (chỉ cần xoá RAM, không tốn Flash). `.isr_vector`: vùng chứa vector table, luôn phải nằm ở đầu vùng Flash/RAM ứng với VTOR. |
| **SysTick** | Timer 24-bit tích hợp sẵn trong lõi Cortex‑M (không phải ngoại vi STM32), thường dùng làm nguồn tick hệ thống (1ms) cho RTOS hoặc hàm delay. |
| **Bootloader "boot selector" vs "firmware updater"** | Dự án này thuộc loại **boot selector tĩnh** (chọn 1 trong N ảnh có sẵn dựa trên GPIO) — khác với bootloader OTA/update (nhận file qua UART/USB/CAN, ghi Flash, rồi mới chọn ảnh để chạy). Đây là bước nền tảng, mở rộng thêm sẽ thành bootloader update firmware đầy đủ. |

## 9. Gợi ý hướng phát triển tiếp (nếu cần)

- Thêm `SCB->VTOR = FLASH_BASE + APP_OFFSET;` vào đầu `main()` của App1/App2 (mục 5.3.1).
- Giới hạn `LENGTH` của App1 về đúng 16K (hoặc kích thước sector thực tế dành cho nó) để tránh chồng lấn với App2.
- Thêm cơ chế xác thực ảnh (ví dụ kiểm tra giá trị SP tại `ORIGIN+0` nằm trong khoảng RAM hợp lệ `0x20000000–0x2001FFFF` trước khi nhảy) để tránh HardFault khi Flash trống/lỗi.
- Thêm debounce + pull-up/pull-down rõ ràng cho nút chọn app.

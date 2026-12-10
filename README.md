# Tiva C (TM4C123G) Gömülü Sistem Projeleri

**TM4C123GH6PM** (ARM Cortex-M4F, 40 MHz) LaunchPad üzerinde, **C** ve **TivaWare DriverLib** ile yazılmış projeler.
Her proje bir öncekinin üzerine kuruluyor: LCD sürücüsü → buton okuma → zamanlayıcı kesmesi → UART haberleşme → ADC ile sensör okuma.

| # | Proje | Çevre birimleri | Öne çıkan konu |
|---|---|---|---|
| 01 | [HD44780 LCD Sürücüsü](01-lcd-surucu) | GPIO | 4-bit LCD protokolünü sıfırdan yazmak |
| 02 | [Buton Debounce ile LED Hızı](02-buton-debounce) | GPIO, dahili pull-up | Bloklamayan yazılımsal debounce, kenar algılama |
| 03 | [Timer Kesmesi ile Dijital Saat](03-timer-kesmesi-dijital-saat) | Timer0, NVIC, LCD | Periyodik kesme, ISR–ana döngü bayrak yapısı |
| 04 | [UART Saat Senkronizasyon Protokolü](04-uart-saat-protokolu) | UART0, Timer0, LCD | Paket tabanlı seri protokol, giriş doğrulama |
| 05 | [LM35 Sıcaklık Ölçümü + UART Telemetri](05-adc-lm35-sicaklik) | ADC0, UART0, Timer0, LCD | 4 örnekli ADC ortalaması, sabit noktalı hesap, PC'ye veri akışı |

## Donanım

- EK-TM4C123GXL LaunchPad
- 16x2 karakter LCD (HD44780) – 4-bit mod
- LM35 sıcaklık sensörü (proje 05)

### LCD bağlantısı (tüm projelerde aynı)

| LCD | TM4C123 |
|---|---|
| RS | PB0 |
| E | PB1 |
| D4 – D7 | PB4 – PB7 |
| RW | GND |

## Derleme

1. **Code Composer Studio** ve **TivaWare C Series 2.2.0.295** kurun (varsayılan yol: `C:\ti\TivaWare_C_Series-2.2.0.295`).
2. *File → Import → CCS Projects* ile istediğiniz proje klasörünü seçin.
3. Derleyip *Debug* ile karta yükleyin.

> TivaWare farklı bir klasördeyse proje ayarlarındaki *Include Options* ve *File Search Path* yollarını güncelleyin.

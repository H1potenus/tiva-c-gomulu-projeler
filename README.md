# Mikroişlemciler Dersi — Tiva C (TM4C123G) Ödevleri

**TM4C123GH6PM** LaunchPad üzerinde, C ve TivaWare DriverLib ile yazılmış ödev projeleri. Her klasörde projeyi anlatan kısa bir README var.

<p align="center">
  <img src="fotolar/devre-kurulumu.jpg" width="38%" alt="LaunchPad, 16x2 LCD ve LM35 ile breadboard kurulumu">
  &nbsp;
  <img src="fotolar/pc-arayuzu.jpg" width="58%" alt="UART üzerinden saat ve LM35 sıcaklığını gösteren PC arayüzü">
</p>
<p align="center"><i>Solda: kart, LCD'de saat + ADC + sıcaklık. Sağda: UART ile saati gönderen / sıcaklığı okuyan PC arayüzü.</i></p>

| No | Proje | Konu |
|---|---|---|
| Ödev 1 | [lcd-surucu-odev1](lcd-surucu-odev1) | HD44780 16x2 LCD sürücüsü (4-bit), kayan yazı |
| Ödev 2 | [buton-debounce-odev2](buton-debounce-odev2) | İki butonla LED yanıp sönme hızı, yazılımsal debounce |
| Ödev 3 | [timer-dijital-saat-odev3](timer-dijital-saat-odev3) | Timer0 kesmesi ile LCD'de dijital saat |
| Ödev 4 | [uart-saat-protokolu-odev4](uart-saat-protokolu-odev4) | UART üzerinden PC ile saat senkronizasyon protokolü |
| Ödev 5 | [adc-sicaklik-olcumu-odev5](adc-sicaklik-olcumu-odev5) | ADC ile LM35 sıcaklık ölçümü, LCD + UART telemetri |
| Örnek | [uart-temel-haberlesme](uart-temel-haberlesme) | UART0 ile ilk seri haberleşme (Ödev 4'ün temeli) |

## Donanım

- EK-TM4C123GXL LaunchPad
- 16x2 karakter LCD (HD44780), 4-bit mod: RS → PB0, E → PB1, D4–D7 → PB4–PB7, RW → GND
- LM35 sıcaklık sensörü (Ödev 5): Vout → PE3

## Açmak için

1. **Code Composer Studio** ve **TivaWare C Series 2.2.0.295** kurun (`C:\ti\TivaWare_C_Series-2.2.0.295`).
2. *File → Import → CCS Projects* ile istediğiniz klasörü seçin.
3. Derleyip *Debug* ile karta yükleyin.

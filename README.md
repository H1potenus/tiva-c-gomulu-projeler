# ADC ile Sıcaklık Ölçümü (LM35) — Ödev 5

[UART saat protokolünün (Ödev 4)](../uart-saat-protokolu-odev4) üzerine **ADC ile LM35 sıcaklık ölçümü** eklenmiş hâli.
Kart her saniye sıcaklığı ölçer, LCD'de gösterir ve bilgisayara veri satırı gönderir.

## LCD yerleşimi

```
┌────────────────┐
│12:34:56  A=0310│   saat · ham ADC değeri
│PC bagli  25.3°C│   durum mesajı · sıcaklık
└────────────────┘
```

## Bağlantı

| LM35 bacağı | TM4C123 |
|---|---|
| +Vs | VBUS (5 V) – LM35 en az 4 V ister |
| Vout | PE3 (AIN0) |
| GND | GND |

## Ölçüm

- **ADC0, Sequencer 1**, işlemci tetiklemeli; aynı kanaldan **4 örnek** alınıp ortalanır (gürültü azaltma).
- 12-bit ADC, 3.3 V referans: `mV = ADC × 3300 / 4095`
- LM35 **10 mV/°C** verdiği için mV değeri doğrudan *sıcaklık × 10* olur → kayan nokta (float) kullanmadan `25.3 °C` hesaplanır.

## Protokol

Ödev 4'teki tüm komutlar geçerli, ek olarak kart her saniye şunu gönderir:

```
D=0310,0253      → ADC = 310, sıcaklık = 25.3 °C
```

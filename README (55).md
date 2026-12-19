# UART Temel Haberleşme

Tiva C'de UART0'ı kurup bilgisayarla ilk seri haberleşmeyi yapan başlangıç örneği. [UART saat protokolü (Ödev 4)](../uart-saat-protokolu-odev4) bunun üzerine kuruldu.

**UART0 · 9600 baud · 8N1** (LaunchPad'in USB sanal COM portu, PA0/PA1)

## Ne yapıyor?

1. Kart açılınca bilgisayara `ABC` gönderir.
2. Sonra bekler: bilgisayardan herhangi bir karakter geldiğinde `ack` diye cevap verir.

## Yapılandırma adımları

```
SysCtlPeripheralEnable (UART0, GPIOA)
  → GPIOPinConfigure (PA0 = U0RX, PA1 = U0TX)
  → GPIOPinTypeUART
  → UARTConfigSetExpClk (9600, 8 bit, 1 stop, parity yok)
  → UARTEnable
```

- Gelen veri ana döngüde `UARTCharsAvail` ile yoklanır (polling), kesme kullanılmaz.

## Deneme

PuTTY, Tera Term ya da Arduino Serial Monitor ile kartın COM portuna 9600 baud'da bağlanın, bir tuşa basın: `ack` cevabını görmelisiniz.

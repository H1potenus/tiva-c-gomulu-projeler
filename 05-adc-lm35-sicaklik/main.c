/*
 * Tiva C (TM4C123G) - PC'den saat al, LCD'de goster, saati kendisi ilerletsin
 *                     + LM35 ile sicaklik olc, ADC degerini ve sicakligi LCD'ye ve PC'ye gonder
 *
 * Protokol (PC -> kart):  "#SS:DD:ss\n" saati ayarla | "$yazi\n" LCD 2. satira yaz (en fazla 9 harf)
 *                         "?" kartin saatini sor  | "!" PC baglantiyi kesti
 * Protokol (kart -> PC):  "HAZIR" acilista | "OK" ayarlandi | "ERR" hatali veri
 *                         "T=SS:DD:ss" saat cevabi | "YOK" saat henuz ayarlanmadi
 *                         "D=AAAA,SSSS" her saniye: AAAA = 4 haneli ADC, SSSS = sicaklik x10 (0253 = 25.3 C)
 *
 * LCD yerlesimi (16x2):   |12:34:56  A=0310|   1. satir: saat sol ustte, ADC sag ustte
 *                         |PC bagli  25.3oC|   2. satir: mesaj sol altta (9 harf), sicaklik sag altta
 *
 * LM35DZ baglantisi (duz yuzu sana bakarken soldan saga):
 *   1. bacak +Vs  -> VBUS (5V)   LM35 en az 4V ister, 3.3V'a baglama
 *   2. bacak Vout -> PE3 (AIN0)  10 mV / derece  (25 C = 250 mV)
 *   3. bacak GND  -> GND
 */
#include "stdbool.h"
#include "stdint.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "inc/hw_memmap.h"
#include "inc/hw_ints.h"
#include "inc/hw_uart.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/gpio.c"
#include "driverlib/uart.h"
#include "driverlib/uart.c"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"
#include "driverlib/adc.h"                                  // YENI: ADC fonksiyonlari (ilk ADC odevindeki gibi)

#define RS     GPIO_PIN_0                                   // LCD RS -> PB0 (0=komut, 1=karakter)
#define EN     GPIO_PIN_1                                   // LCD E  -> PB1 (dusen kenarda LCD okur)
#define VERI   (GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7) // LCD D4-D7 -> PB4-PB7
#define LED    GPIO_PIN_1                                   // kirmizi LED -> PF1 (saniye gostergesi)
#define SENSOR GPIO_PIN_3                                   // YENI: LM35 cikisi -> PE3 (= ADC kanal 0, AIN0)
#define MESAJ_BOY 9                                         // YENI: 2. satirda mesaja kalan yer (sag tarafta sicaklik var)

volatile int saniyeDoldu = 0;  // timer kesmesi 1 yapar, main 0 yapar (volatile: derleyici her seferinde RAM'den okusun)
int saat = 0;                  // kartin kendi saati
int dakika = 0;
int saniye = 0;
int saatAyarli = 0;            // PC'den gecerli saat geldi mi? (0=hayir, 1=evet)
int ledDurum = 0;              // LED su an yanik mi
char tampon[16];               // '#' veya '$' sonrasi gelen karakterler
int indeks = 0;                // tampona yazilacak siradaki yer
int tur = 0;                   // 0 = paket yok, 1 = saat paketi (#), 2 = mesaj paketi ($)
int birMs;                     // 1 ms bekleme icin SysCtlDelay degeri
uint32_t adcDizi[4];           // YENI: ADC'nin 4 olcumu (ADCSequenceDataGet uint32_t dizi istedigi icin uint32_t)
int adcDeger = 0;              // YENI: 4 olcumun ortalamasi (0 - 4095)
int sicaklikOnda = 0;          // YENI: sicaklik x10 (253 = 25.3 C), kesirli sayi kullanmamak icin

void bekleMs(int ms)
{
    SysCtlDelay(birMs * ms);                        // ms kadar bos dongu
}

/* ---------------- LCD (4 bit) ---------------- */
void lcdNibble(int deger)                           // deger'in UST 4 bitini LCD'ye ver
{
    GPIOPinWrite(GPIO_PORTB_BASE, VERI, deger);     // ust 4 bit PB4-PB7'ye denk geliyor, kaydirma gerekmez
    GPIOPinWrite(GPIO_PORTB_BASE, EN, EN);          // E = 1
    SysCtlDelay(birMs / 20);                        // ~50 us
    GPIOPinWrite(GPIO_PORTB_BASE, EN, 0);           // E = 0 -> LCD veriyi bu anda okur
    SysCtlDelay(birMs / 20);                        // LCD islesin (busy flag okumadigimiz icin bekliyoruz)
}

void lcdGonder(int deger, int rsDurum)              // 8 bitlik degeri 2 parcada gonder
{
    if(rsDurum == 1){
        GPIOPinWrite(GPIO_PORTB_BASE, RS, RS);      // RS=1 -> karakter
    }
    else{
        GPIOPinWrite(GPIO_PORTB_BASE, RS, 0);       // RS=0 -> komut
    }
    lcdNibble(deger & 0xF0);                        // once ust 4 bit
    lcdNibble((deger << 4) & 0xF0);                 // sonra alt 4 bit (4 sola kaydirip uste tasidik)
}

void lcdKomut(int komut)
{
    lcdGonder(komut, 0);                            // komut gonder
    if(komut == 0x01 || komut == 0x02){
        bekleMs(2);                                 // temizle / basa don yavas komutlar, 2 ms ister
    }
}

void lcdKarakter(char c)
{
    lcdGonder(c, 1);                                // tek karakter yaz
}

void lcdYazi(char *yazi)
{
    int i = 0;
    while(yazi[i] != 0){                            // yazi sonu (0) gelene kadar
        lcdKarakter(yazi[i]);                       // karakteri yaz
        i++;                                        // sonrakine gec
    }
}

void lcdGit(int satir, int sutun)
{
    if(satir == 0){
        lcdKomut(0x80 + sutun);                     // 1. satir adresi 0x00'dan baslar
    }
    else{
        lcdKomut(0xC0 + sutun);                     // 2. satir adresi 0x40'tan baslar
    }
}

void lcdIkiHane(int sayi)                           // 7 -> "07" gibi iki haneli yaz
{
    lcdKarakter('0' + sayi / 10);                   // onlar basamagi (sayi + '0' = ASCII)
    lcdKarakter('0' + sayi % 10);                   // birler basamagi
}

void lcdDortHane(int sayi)                          // YENI: 24 -> "0024" gibi dort haneli yaz
{
    lcdKarakter('0' + sayi / 1000);                 // binler   (310 / 1000 = 0)
    lcdKarakter('0' + (sayi / 100) % 10);           // yuzler   (310 / 100 = 3, 3 % 10 = 3)
    lcdKarakter('0' + (sayi / 10) % 10);            // onlar    (310 / 10 = 31, 31 % 10 = 1)
    lcdKarakter('0' + sayi % 10);                   // birler   (310 % 10 = 0)
}

void lcdBaslat(void)
{
    bekleMs(50);                                    // LCD acilisini bekle
    GPIOPinWrite(GPIO_PORTB_BASE, RS | EN, 0);      // RS=0, E=0
    lcdNibble(0x30); bekleMs(5);                    // datasheet'teki baslatma sirasi (3 kez 0x3)
    lcdNibble(0x30); bekleMs(1);
    lcdNibble(0x30); bekleMs(1);
    lcdNibble(0x20); bekleMs(1);                    // 4 bit moda gec
    lcdKomut(0x28);                                 // 4 bit, 2 satir, 5x8 font
    lcdKomut(0x0C);                                 // ekran acik, imlec kapali
    lcdKomut(0x06);                                 // yazdikca saga ilerle
    lcdKomut(0x01);                                 // ekrani temizle
}

/* ---------------- Ekran / UART yardimcilari ---------------- */
void ekranSaat(void)                                // 1. satirin solu: SS:DD:ss
{
    lcdGit(0, 0);                                   // sol ust kose
    lcdIkiHane(saat);
    lcdKarakter(':');
    lcdIkiHane(dakika);
    lcdKarakter(':');
    lcdIkiHane(saniye);
}

void ekranAdc(void)                                 // YENI: 1. satirin sagi: A=0310
{
    lcdGit(0, 10);                                  // 1. satir 11. kutu (10,11 "A=", 12-15 rakamlar)
    lcdYazi("A=");                                  // ADC oldugunu belli et
    lcdDortHane(adcDeger);                          // 4 haneli ADC degeri
}

void ekranSicaklik(void)                            // YENI: 2. satirin sagi: 25.3oC (sag alt kose)
{
    int deger = sicaklikOnda;                       // 253 gibi (x10)
    if(deger > 999){
        deger = 999;                                // 99.9'dan buyugu ekrana sigmaz (LM35DZ zaten 0-100 C)
    }
    lcdGit(1, 10);                                  // 2. satir 11. kutu -> 6 karakter = satir sonuna kadar
    lcdKarakter('0' + deger / 100);                 // onlar basamagi  (253 / 100 = 2)
    lcdKarakter('0' + (deger / 10) % 10);           // birler basamagi (253 / 10 = 25, 25 % 10 = 5)
    lcdKarakter('.');                               // ondalik nokta
    lcdKarakter('0' + deger % 10);                  // ondalik basamak (253 % 10 = 3)
    lcdKarakter(0xDF);                              // HD44780 tablosunda 0xDF = derece isareti
    lcdKarakter('C');                               // Celsius
}

void ekranDurum(char *yazi)                         // 2. satirin soluna durum mesaji yaz (en fazla 9 harf)
{
    int i = 0;
    lcdGit(1, 0);                                   // 2. satir basi
    while(yazi[i] != 0){
        if(i == MESAJ_BOY){
            break;                                  // 9 harften fazlasi sicakligin ustune binmesin
        }
        lcdKarakter(yazi[i]);
        i++;
    }
    while(i < MESAJ_BOY){                           // kalan yeri bosluk ile sil
        lcdKarakter(' ');                           // (eski uzun mesajdan harf kalmasin)
        i++;
    }
}

void uartYazi(char *yazi)
{
    int i = 0;
    while(yazi[i] != 0){
        UARTCharPut(UART0_BASE, yazi[i]);           // karakter karakter PC'ye gonder
        i++;
    }
}

void uartIkiHane(int sayi)
{
    UARTCharPut(UART0_BASE, '0' + sayi / 10);       // onlar
    UARTCharPut(UART0_BASE, '0' + sayi % 10);       // birler
}

void uartDortHane(int sayi)                         // YENI: "0310" gibi 4 hane gonder
{
    UARTCharPut(UART0_BASE, '0' + sayi / 1000);       // binler
    UARTCharPut(UART0_BASE, '0' + (sayi / 100) % 10); // yuzler
    UARTCharPut(UART0_BASE, '0' + (sayi / 10) % 10);  // onlar
    UARTCharPut(UART0_BASE, '0' + sayi % 10);         // birler
}

void saatiGonder(void)                              // PC '?' sorunca cevap
{
    if(saatAyarli == 0){
        uartYazi("YOK\r\n");                        // henuz saat ayarlanmadi
        return;
    }
    uartYazi("T=");
    uartIkiHane(saat);
    UARTCharPut(UART0_BASE, ':');
    uartIkiHane(dakika);
    UARTCharPut(UART0_BASE, ':');
    uartIkiHane(saniye);
    uartYazi("\r\n");                               // satir sonu -> PC mesajin bittigini anlar
}

void olcumGonder(void)                              // YENI: her saniye "D=0310,0253" gonder
{
    uartYazi("D=");                                 // D = data, PC bu satiri grafik/etiket icin ayirir
    uartDortHane(adcDeger);                         // ADC 4 hane
    UARTCharPut(UART0_BASE, ',');                   // ayirici
    uartDortHane(sicaklikOnda);                     // sicaklik x10 (0253), PC 10'a bolup 25.3 yapar
    uartYazi("\r\n");                               // satir sonu
}

void hataVer(void)
{
    uartYazi("ERR\r\n");                            // PC'ye hata bildir
    ekranDurum("Hata!");                            // LCD'de de goster (9 harfe sigsin diye kisaldi)
}

/* ---------------- ADC: LM35 olcumu (YENI) ---------------- */
void adcOku(void)
{
    ADCIntClear(ADC0_BASE, 1);                        // onceki olcumun bayragini indir
    ADCProcessorTrigger(ADC0_BASE, 1);                // olcumu baslat (sequencer 1, 4 adim)
    while(ADCIntStatus(ADC0_BASE, 1, false) == 0){}   // 4 adim bitene kadar bekle (birkac mikrosaniye)
    ADCSequenceDataGet(ADC0_BASE, 1, adcDizi);        // 4 sonucu diziye al

    adcDeger = (adcDizi[0] + adcDizi[1] + adcDizi[2] + adcDizi[3] + 2) / 4; // ortalama (+2 = yuvarlama)

    // 12 bit ADC, 3.3V referans:  mV = adc * 3300 / 4095
    // LM35 10 mV/derece -> 1 mV = 0.1 derece, yani mV degeri dogrudan "sicaklik x10" olur
    sicaklikOnda = (adcDeger * 3300) / 4095;          // ornek: adc 310 -> 249 -> 24.9 C
}

void komutIsle(void)                                // tampondaki "SS:DD:ss"yi kontrol et ve uygula
{
    int i, s, d, sn;

    if(indeks != 8){                                // tam 8 karakter gelmeli
        hataVer();
        return;
    }
    for(i = 0; i < 8; i++){
        if(i == 2 || i == 5){
            if(tampon[i] != ':'){                   // 3. ve 6. karakter ':' olmali
                hataVer();
                return;
            }
        }
        else{
            if(tampon[i] < '0' || tampon[i] > '9'){ // digerleri rakam olmali
                hataVer();
                return;
            }
        }
    }
    s  = (tampon[0] - '0') * 10 + (tampon[1] - '0'); // '1','4' -> 14 (ASCII'den sayiya)
    d  = (tampon[3] - '0') * 10 + (tampon[4] - '0');
    sn = (tampon[6] - '0') * 10 + (tampon[7] - '0');
    if(s > 23 || d > 59 || sn > 59){                // 25:70:99 gibi anlamsiz saatleri reddet
        hataVer();
        return;
    }
    saat = s;                                       // her sey dogru -> kartin saatini degistir
    dakika = d;
    saniye = sn;
    saatAyarli = 1;
    ekranSaat();                                    // hemen ekrana bas
    ekranDurum("Saat OK");                          // 9 harfe sigsin diye kisaldi
    uartYazi("OK\r\n");                             // PC'ye onay
}

void mesajIsle(void)                                // '$' ile gelen yaziyi LCD 2. satirin soluna bas
{
    int i;
    lcdGit(1, 0);                                   // 2. satir basi
    for(i = 0; i < MESAJ_BOY; i++){                 // sadece 9 kutu, sag taraf sicakligin
        if(i < indeks){
            lcdKarakter(tampon[i]);                 // gelen karakter
        }
        else{
            lcdKarakter(' ');                       // kalan yerleri sil
        }
    }
    uartYazi("OK\r\n");                             // PC'ye "aldim" de
}

/* ---------------- Timer kesmesi: sadece bayrak kaldirir ---------------- */
void timerKesmesi(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT); // bayragi temizle, yoksa kesme durmadan tekrar gelir
    saniyeDoldu = 1;                                // 1 saniye doldu haberi; asil is main'de
}

int main(void)
{
    int gelenchar;

    SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_XTAL_16MHZ|SYSCTL_OSC_MAIN); // 40 MHz
    birMs = SysCtlClockGet() / 3000;                // SysCtlDelay 1 tur = 3 cevrim -> 1 ms

    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);    // PC haberlesmesi
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);    // UART pinleri PA0/PA1
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);    // LCD
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);    // YENI: LM35 pini PE3
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);    // LED
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);   // 1 saniye sayaci
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);     // YENI: ADC birimi
    bekleMs(1);                                     // birimlerin saati otursun

    GPIOPinConfigure(GPIO_PA0_U0RX);                // PA0 = RX
    GPIOPinConfigure(GPIO_PA1_U0TX);                // PA1 = TX
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0|GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 9600,
                        UART_CONFIG_WLEN_8|UART_CONFIG_STOP_ONE|UART_CONFIG_PAR_NONE); // 9600 8N1
    UARTEnable(UART0_BASE);

    GPIOPinTypeGPIOOutput(GPIO_PORTB_BASE, RS | EN | VERI); // LCD pinleri cikis
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, LED);            // LED cikis

    // YENI: ADC ayarlari (ilk ADC odevinin aynisi, sadece ic sensor yerine kanal 0 = PE3)
    GPIOPinTypeADC(GPIO_PORTE_BASE, SENSOR);                          // PE3 dijital degil analog giris olsun
    ADCSequenceConfigure(ADC0_BASE, 1, ADC_TRIGGER_PROCESSOR, 0);     // sequencer 1, biz tetikleyince olcsun
    ADCSequenceStepConfigure(ADC0_BASE, 1, 0, ADC_CTL_CH0);           // 1. olcum: kanal 0 (PE3)
    ADCSequenceStepConfigure(ADC0_BASE, 1, 1, ADC_CTL_CH0);           // 2. olcum
    ADCSequenceStepConfigure(ADC0_BASE, 1, 2, ADC_CTL_CH0);           // 3. olcum
    ADCSequenceStepConfigure(ADC0_BASE, 1, 3, ADC_CTL_CH0|ADC_CTL_IE|ADC_CTL_END); // 4. olcum, bitince bayrak kaldir, son adim
    ADCSequenceEnable(ADC0_BASE, 1);                                  // sequencer'i calistir

    lcdBaslat();
    lcdYazi("--:--:--  A=0000");                    // saat gelene kadar cizgi, ADC sag ustte
    ekranDurum("PC bekle");                         // 9 harfe sigsin diye kisaldi
    lcdGit(1, 10);                                  // sag alt kose
    lcdYazi("--.-");                                // ilk olcume kadar bos sicaklik
    lcdKarakter(0xDF);                              // derece isareti
    lcdKarakter('C');

    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);              // surekli tekrar eden sayac
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);     // 40.000.000 cevrim = 1 sn
    TimerIntRegister(TIMER0_BASE, TIMER_A, timerKesmesi);         // kesme gelince bu fonksiyon
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);              // sayac bitince kesme uret
    IntEnable(INT_TIMER0A);                                       // NVIC'te izin ver
    IntMasterEnable();                                            // tum kesmelere izin
    TimerEnable(TIMER0_BASE, TIMER_A);                            // saymaya basla

    uartYazi("HAZIR\r\n");                          // kart acildi haberi

    while(1){
        /* 1) PC'den karakter geldiyse isle (onceki odevle ayni) */
        if(UARTCharsAvail(UART0_BASE)){
            gelenchar = UARTCharGet(UART0_BASE);    // 1 karakter al

            if(gelenchar == '#'){                   // saat paketi basliyor
                indeks = 0;                         // tamponu bastan doldur
                tur = 1;
            }
            else if(gelenchar == '$'){              // mesaj paketi basliyor
                indeks = 0;
                tur = 2;
            }
            else if(gelenchar == '?'){              // PC kartin saatini soruyor
                saatiGonder();
            }
            else if(gelenchar == '!'){              // PC portu kapatiyor
                ekranDurum("PC yok");               // saat ve olcum yine de devam eder
            }
            else if(gelenchar == '\n' || gelenchar == '\r'){ // paket bitti
                if(tur == 1){
                    komutIsle();                    // saat mi? kontrol et, uygula
                }
                else if(tur == 2){
                    mesajIsle();                    // mesaj mi? ekrana yaz
                }
                tur = 0;                            // yeni paketi bekle
            }
            else if(tur != 0){                      // baslangic ile '\n' arasindaki karakterler
                if(indeks < 16){
                    tampon[indeks] = gelenchar;     // tampona ekle
                    indeks++;
                }
                else{
                    hataVer();                      // 16'dan uzun -> bozuk paket
                    tur = 0;
                }
            }
        }

        /* 2) 1 saniye dolduysa saati ilerlet, sicakligi olc */
        if(saniyeDoldu == 1){
            saniyeDoldu = 0;                        // bayragi indir
            saniye++;
            if(saniye == 60){ saniye = 0; dakika++; }
            if(dakika == 60){ dakika = 0; saat++; }
            if(saat == 24){ saat = 0; }

            if(ledDurum == 0){                      // LED her saniye yan/son -> kart calisiyor
                GPIOPinWrite(GPIO_PORTF_BASE, LED, LED);
                ledDurum = 1;
            }
            else{
                GPIOPinWrite(GPIO_PORTF_BASE, LED, 0);
                ledDurum = 0;
            }

            if(saatAyarli == 1){
                ekranSaat();                        // ayarlandiysa ekrani guncelle
            }

            adcOku();                               // YENI: LM35'i olc (adcDeger, sicaklikOnda dolar)
            ekranAdc();                             // YENI: sag uste 4 haneli ADC
            ekranSicaklik();                        // YENI: sag alta sicaklik
            olcumGonder();                          // YENI: PC'ye "D=0310,0253" gonder (grafik icin)
        }
    }
}

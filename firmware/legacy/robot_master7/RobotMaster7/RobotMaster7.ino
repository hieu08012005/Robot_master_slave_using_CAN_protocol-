#include <Arduino.h>
#include "app_config.h"
#include "platform_esp32.h"
#include "master_control.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select ESP32S3 Dev Module"
#endif
#if ARDUINO_USB_CDC_ON_BOOT
#error "Disable USB CDC On Boot; use USB-UART because GPIO19/20 are I2C"
#endif
static parallel_i2c_t bus;
static master_control_t control;
static as5600_sample_t samples[7];
static bool ready=false;
static uint32_t boot_at=0, sample_at=0, log_at=0;
void setup()
{
    Serial.setTxBufferSize(2048);
    Serial.begin(UART_BAUD_RATE,SERIAL_8N1,UART_RX_PIN,UART_TX_PIN);
    Serial1.begin(UART_BAUD_RATE,SERIAL_8N1,SLAVE_RX_PIN,SLAVE_TX_PIN);
    master_init(&control);
    for(unsigned i=0;i<7;++i) samples[i].result=AS5600_I2C_ERROR;
    parallel_i2c_io_t io;
    ready=platform_esp32_init(&io) && parallel_i2c_init(&bus,&io,7,I2C_HALF_PERIOD_US,I2C_SCL_TIMEOUT_US);
    boot_at=millis();
    Serial.println("MASTER7: giu master o tu the HOME thang dung. Slave phai HOME truoc.");
    Serial.println("Cho 3 giay, sau do lay zero khi 7 encoder OK va dung yen 1 giay.");
    Serial.println("UART slave TX=17,115200. 'p': khoa gui; 'r': cho phep lai sau loi (giu zero).");
    if(!ready) Serial.println("INIT_ERROR");
}
void loop()
{
    uint32_t now=millis();
    master_watchdog(&control,now);
    if(ready && (uint32_t)(now-boot_at)>=BOOT_SETTLE_MS && (uint32_t)(now-sample_at)>=SAMPLE_MS) {
        sample_at=now;
        as5600_read_all(&bus,samples);
        master_sample(&control,samples,millis());
    }
    if(Serial.available()) {
        char c=(char)Serial.read();
        if(c=='p') control.mode=MASTER_FAULT;
        if(c=='r') Serial.println(master_rearm(&control,samples,millis()) ? "REARM_OK" : "REARM_REFUSED: can du zero va 7 encoder OK");
    }
    char frame[96];int next[8];
    size_t n=ready ? master_frame(&control,millis(),next,frame,sizeof(frame)) : 0;
    if(n && Serial1.availableForWrite()>=(int)n) {
        if(Serial1.write((const uint8_t*)frame,n)==n) master_sent(&control,next,millis());
        else control.mode=MASTER_FAULT;
    }
    if((uint32_t)(now-log_at)>=500U) {
        log_at=now;
        Serial.printf("state=%s zero=%u/%u",control.mode==MASTER_ZERO?"ZERO":control.mode==MASTER_RUN?"RUN":"FAULT",control.count,(unsigned)ZERO_SAMPLES);
        for(unsigned i=0;i<7;++i) Serial.printf(" E%u=%u/%s",i+1,(unsigned)samples[i].raw,as5600_result_text(samples[i].result));
        Serial.print(" | sent:");for(unsigned i=0;i<8;++i) Serial.printf(" %d",control.sent[i]);Serial.println();
    }
    delay(1);
}

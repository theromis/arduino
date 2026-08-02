#include <Arduino.h>

//constexpr uint8_t RI_PIN = 10;
constexpr uint8_t RI_PIN = LED_BUILTIN;


// Команды, известные для Onkyo TX-SR304.
constexpr uint16_t RI_INPUT_CD     = 0x020;
constexpr uint16_t RI_INPUT_TAPE   = 0x070;
constexpr uint16_t RI_INPUT_DVD    = 0x120;
constexpr uint16_t RI_INPUT_HDD    = 0x170;
constexpr uint16_t RI_INPUT_VIDEO2 = 0x1A0;

constexpr uint16_t RI_VOLUME_UP   = 0x1A2;
constexpr uint16_t RI_VOLUME_DOWN = 0x1A3;
constexpr uint16_t RI_MUTE        = 0x1A4;
constexpr uint16_t RI_POWER_OFF   = 0x1AE;
constexpr uint16_t RI_POWER_ON    = 0x1AF;

void writeHeader()
{
    digitalWrite(RI_PIN, HIGH);
    delayMicroseconds(3000);

    digitalWrite(RI_PIN, LOW);
    delayMicroseconds(1000);
}

void writeBit(bool value)
{
    digitalWrite(RI_PIN, HIGH);
    delayMicroseconds(1000);

    digitalWrite(RI_PIN, LOW);

    if (value) {
        delayMicroseconds(2000);
    } else {
        delayMicroseconds(1000);
    }
}

void writeFooter()
{
    digitalWrite(RI_PIN, HIGH);
    delayMicroseconds(1000);

    digitalWrite(RI_PIN, LOW);
    delay(20);
}

void sendRI(uint16_t command)
{
    command &= 0x0FFF; // RI-команда — 12 бит

    writeHeader();

    // Передача от старшего бита к младшему
    for (int bit = 11; bit >= 0; --bit) {
        writeBit(command & (1U << bit));
    }

    writeFooter();
}

void setup()
{
    Serial.begin(115200);

    pinMode(RI_PIN, OUTPUT);
    digitalWrite(RI_PIN, LOW);

    Serial.println(
        "Commands: +=volume up, -=volume down, m=mute, "
        "1=power on, 0=power off, c=CD, t=TAPE, d=DVD, "
        "h=HDD/VIDEO3, v=VIDEO2"
    );
}

void loop()
{
    if (!Serial.available()) {
        return;
    }

    const char command = Serial.read();

    switch (command) {
        case '+':
            Serial.println("+ Pressed");
            sendRI(RI_VOLUME_UP);
            break;

        case '-':
            Serial.println("- Pressed");
            sendRI(RI_VOLUME_DOWN);
            break;

        case 'm':
            Serial.println("m Pressed");
            sendRI(RI_MUTE);
            break;

        case '1':
            Serial.println("1 Pressed");
            sendRI(RI_POWER_ON);
            break;

        case '0':
            Serial.println("0 Pressed");
            sendRI(RI_POWER_OFF);
            break;

        case 'c':
            Serial.println("Input: CD");
            sendRI(RI_INPUT_CD);
            break;

        case 't':
            Serial.println("Input: TAPE");
            sendRI(RI_INPUT_TAPE);
            break;

        case 'd':
            Serial.println("Input: DVD");
            sendRI(RI_INPUT_DVD);
            break;

        case 'h':
            Serial.println("Input: HDD/VIDEO3");
            sendRI(RI_INPUT_HDD);
            break;

        case 'v':
            Serial.println("Input: VIDEO2");
            sendRI(RI_INPUT_VIDEO2);
            break;
    }
}

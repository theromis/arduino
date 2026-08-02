#include <Arduino.h>

// Yamaha HTR-5860: experimental infrared control for Remote ID1.
// Connect an external IR LED:
//   IR_LED_PIN -> 180..220 ohm resistor -> LED anode (long lead)
//   LED cathode (short lead / flat side) -> GND
// Keep the LED close to and pointed at the receiver's IR sensor.
constexpr uint8_t IR_LED_PIN = LED_BUILTIN;

// Raw NEC frames in their on-wire, MSB-first order.
// These are common Yamaha receiver ID1 commands and require testing on HTR-5860.
constexpr uint32_t YAMAHA_POWER_ON   = 0x7E817E81UL;
constexpr uint32_t YAMAHA_STANDBY    = 0x7E81FE01UL;
constexpr uint32_t YAMAHA_VOLUME_UP  = 0x5EA158A7UL;
constexpr uint32_t YAMAHA_VOLUME_DOWN = 0x5EA1D827UL;
constexpr uint32_t YAMAHA_MUTE       = 0x5EA138C7UL;

constexpr uint32_t YAMAHA_INPUT_CD       = 0x5EA1A857UL;
constexpr uint32_t YAMAHA_INPUT_TUNER    = 0x5EA16897UL;
constexpr uint32_t YAMAHA_INPUT_DVD      = 0x5EA1837CUL;
constexpr uint32_t YAMAHA_INPUT_DTV_CBL  = 0x5EA12AD5UL;
constexpr uint32_t YAMAHA_INPUT_V_AUX    = 0x5EA1AA55UL;
constexpr uint32_t YAMAHA_INPUT_MD_CDR   = 0x5EA1936CUL;
constexpr uint32_t YAMAHA_INPUT_DVR_VCR2 = 0x5EA1C837UL;
constexpr uint32_t YAMAHA_INPUT_MULTI_CH = 0x5EA1E11EUL;

// Approximately 38 kHz with about 1/3 duty cycle.
// digitalWriteFast() is provided by the Teensy core.
void writeIrMark(uint16_t durationUs)
{
    while (durationUs >= 26) {
        digitalWriteFast(IR_LED_PIN, HIGH);
        delayMicroseconds(9);
        digitalWriteFast(IR_LED_PIN, LOW);
        delayMicroseconds(17);
        durationUs -= 26;
    }
}

void writeIrSpace(uint16_t durationUs)
{
    digitalWriteFast(IR_LED_PIN, LOW);
    delayMicroseconds(durationUs);
}

void sendNecRaw(uint32_t frame)
{
    // NEC leader.
    writeIrMark(9000);
    writeIrSpace(4500);

    // The constants above are already arranged in transmission order.
    for (int8_t bit = 31; bit >= 0; --bit) {
        writeIrMark(560);
        writeIrSpace((frame & (1UL << bit)) ? 1690 : 560);
    }

    // Stop mark and enough idle time before another command.
    writeIrMark(560);
    writeIrSpace(40000);
}

void sendCommand(const char *name, uint32_t frame)
{
    Serial.print(name);
    Serial.print(": 0x");
    Serial.println(frame, HEX);
    sendNecRaw(frame);
}

void printHelp()
{
    Serial.println("Yamaha HTR-5860 experimental IR commands:");
    Serial.println("  1 / 0  power on / standby");
    Serial.println("  + / -  volume up / down");
    Serial.println("  m      mute");
    Serial.println("  c      input CD");
    Serial.println("  t      input TUNER");
    Serial.println("  d      input DVD");
    Serial.println("  a      input DTV/CBL");
    Serial.println("  v      input V-AUX");
    Serial.println("  e      input MD/CD-R");
    Serial.println("  r      input DVR/VCR2");
    Serial.println("  x      input MULTI CH");
    Serial.println("  h      show this help");
}

void setup()
{
    Serial.begin(115200);

    pinMode(IR_LED_PIN, OUTPUT);
    digitalWriteFast(IR_LED_PIN, LOW);

    printHelp();
}

void loop()
{
    if (!Serial.available()) {
        return;
    }

    switch (Serial.read()) {
        case '1':
            sendCommand("Power ON", YAMAHA_POWER_ON);
            break;

        case '0':
            sendCommand("Standby", YAMAHA_STANDBY);
            break;

        case '+':
            sendCommand("Volume up", YAMAHA_VOLUME_UP);
            break;

        case '-':
            sendCommand("Volume down", YAMAHA_VOLUME_DOWN);
            break;

        case 'm':
            sendCommand("Mute", YAMAHA_MUTE);
            break;

        case 'c':
            sendCommand("Input CD", YAMAHA_INPUT_CD);
            break;

        case 't':
            sendCommand("Input TUNER", YAMAHA_INPUT_TUNER);
            break;

        case 'd':
            sendCommand("Input DVD", YAMAHA_INPUT_DVD);
            break;

        case 'a':
            sendCommand("Input DTV/CBL", YAMAHA_INPUT_DTV_CBL);
            break;

        case 'v':
            sendCommand("Input V-AUX", YAMAHA_INPUT_V_AUX);
            break;

        case 'e':
            sendCommand("Input MD/CD-R", YAMAHA_INPUT_MD_CDR);
            break;

        case 'r':
            sendCommand("Input DVR/VCR2", YAMAHA_INPUT_DVR_VCR2);
            break;

        case 'x':
            sendCommand("Input MULTI CH", YAMAHA_INPUT_MULTI_CH);
            break;

        case 'h':
            printHelp();
            break;
    }
}

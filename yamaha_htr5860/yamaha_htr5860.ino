#include <Arduino.h>

// Yamaha HTR-5860 infrared control for Teensy++ 2.0.
// Connect an external IR LED through a 180-220 ohm resistor to IR_LED_PIN.
constexpr uint8_t IR_LED_PIN = LED_BUILTIN;

// Software-generated carrier: approximately 38 kHz, 1/3 duty cycle.
constexpr uint16_t IR_PERIOD_US = 26;
constexpr uint16_t IR_HIGH_US   = 9;
constexpr uint16_t IR_LOW_US    = 17;

// NEC frames in on-wire, MSB-first order. Power codes 7A-1D and 7A-1E were
// confirmed on an HTR-5860 configured for Remote ID1.
constexpr uint32_t YAMAHA_POWER_ON   = 0x5EA1B847UL;
constexpr uint32_t YAMAHA_STANDBY    = 0x5EA17887UL;
constexpr uint32_t YAMAHA_VOLUME_UP   = 0x5EA158A7UL;
constexpr uint32_t YAMAHA_VOLUME_DOWN = 0x5EA1D827UL;
constexpr uint32_t YAMAHA_MUTE        = 0x5EA138C7UL;

constexpr uint32_t YAMAHA_INPUT_CD       = 0x5EA1A857UL;
constexpr uint32_t YAMAHA_INPUT_TUNER    = 0x5EA16897UL;
constexpr uint32_t YAMAHA_INPUT_DVD      = 0x5EA1837CUL;
constexpr uint32_t YAMAHA_INPUT_DTV_CBL  = 0x5EA12AD5UL;
constexpr uint32_t YAMAHA_INPUT_V_AUX    = 0x5EA1AA55UL;
constexpr uint32_t YAMAHA_INPUT_MD_CDR   = 0x5EA1936CUL;
constexpr uint32_t YAMAHA_INPUT_DVR_VCR2 = 0x5EA1C837UL;
constexpr uint32_t YAMAHA_INPUT_MULTI_CH = 0x5EA1E11EUL;

void writeIrMark(uint16_t durationUs)
{
    while (durationUs >= IR_PERIOD_US) {
        digitalWriteFast(IR_LED_PIN, HIGH);
        delayMicroseconds(IR_HIGH_US);
        digitalWriteFast(IR_LED_PIN, LOW);
        delayMicroseconds(IR_LOW_US);
        durationUs -= IR_PERIOD_US;
    }
}

void writeIrSpace(uint16_t durationUs)
{
    digitalWriteFast(IR_LED_PIN, LOW);
    delayMicroseconds(durationUs);
}

void sendNecFrame(uint32_t frame)
{
    writeIrMark(9000);
    writeIrSpace(4500);

    for (int8_t bit = 31; bit >= 0; --bit) {
        writeIrMark(560);
        writeIrSpace((frame & (1UL << bit)) ? 1690 : 560);
    }

    writeIrMark(560);
    writeIrSpace(40000);
}

void sendCommand(const char *name, uint32_t frame)
{
    // Send IR before writing to USB Serial so logging cannot disturb timing.
    sendNecFrame(frame);

    if (Serial) {
        Serial.print(name);
        Serial.print(": 0x");
        Serial.println(frame, HEX);
    }
}

void printHelp()
{
    if (!Serial) {
        return;
    }

    Serial.println("Yamaha HTR-5860 IR commands:");
    Serial.println("  1 / 0  power on / standby");
    Serial.println("  = / -  volume up / down");
    Serial.println("  m      mute");
    Serial.println("  c/t/d/a/v/e/r/x  select input");
    Serial.println("  h      show this help");
}

void handleSerialCommand(char command)
{
    switch (command) {
        case '1':
            sendCommand("Power ON", YAMAHA_POWER_ON);
            break;

        case '0':
            sendCommand("Standby", YAMAHA_STANDBY);
            break;

        case '=':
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

void setup()
{
    pinMode(IR_LED_PIN, OUTPUT);
    digitalWriteFast(IR_LED_PIN, LOW);

    Serial.begin(115200);
    printHelp();
}

void loop()
{
    if (Serial.available()) {
        handleSerialCommand(Serial.read());
    }
}

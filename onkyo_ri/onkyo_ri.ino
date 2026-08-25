#include <Arduino.h>

//constexpr uint8_t RI_PIN = 10;
constexpr uint8_t RI_PIN = LED_BUILTIN;
constexpr char FIRMWARE_VERSION[] = "1.0.0";

// Passive scanner inputs. Use suitable level-shifting/protection interfaces;
// neither pin may load or drive the receiver bus.
// These are Arduino pin numbers, not AVR PORTD bit numbers. On Teensy++ 2.0:
// Arduino pin 8 = PE0, Arduino pin 9 = PE1 (there are no PD8 or PD9 pins).
constexpr uint8_t RI_SCAN_PIN = 8; // Teensy++ 2.0 pin 8 / PE0
constexpr uint8_t CEC_PIN = 9;     // Teensy++ 2.0 pin 9 / PE1

constexpr uint8_t CEC_MAX_FRAME_BYTES = 16;


// Команды, известные для Onkyo TX-SR304.
constexpr uint16_t RI_INPUT_CD     = 0x020;
constexpr uint16_t RI_INPUT_TAPE   = 0x070;
constexpr uint16_t RI_INPUT_DVD    = 0x120;
constexpr uint16_t RI_INPUT_HDD    = 0x170;
constexpr uint16_t RI_INPUT_VIDEO2 = 0x1A0;

constexpr uint16_t RI_POWER_ON_CD     = 0x02F;
constexpr uint16_t RI_POWER_ON_TAPE   = 0x07F;
constexpr uint16_t RI_POWER_ON_DVD    = 0x12F;
constexpr uint16_t RI_POWER_ON_HDD    = 0x17F;
constexpr uint16_t RI_POWER_ON_VIDEO2 = 0x1AF;

constexpr uint16_t RI_VOLUME_UP   = 0x1A2;
constexpr uint16_t RI_VOLUME_DOWN = 0x1A3;
constexpr uint16_t RI_MUTE        = 0x1A4;
constexpr uint16_t RI_POWER_OFF   = 0x1AE;
constexpr uint16_t RI_POWER_ON    = RI_POWER_ON_VIDEO2;

// Экспериментальные общие команды, известные для некоторых Onkyo A-серий.
constexpr uint16_t RI_GENERIC_VOLUME_UP   = 0x002;
constexpr uint16_t RI_GENERIC_VOLUME_DOWN = 0x003;

// Экспериментальные команды выбора VIDEO для проверки на HT-R340.
constexpr uint16_t RI_TEST_VIDEO1 = 0xAA2;
constexpr uint16_t RI_TEST_VIDEO2 = 0xAA0;
constexpr uint16_t RI_TEST_VIDEO3 = 0xAA1;

uint16_t activeInputGroup = RI_INPUT_VIDEO2;

struct CecScannerState {
    bool previousLevel;
    bool receiving;
    uint8_t slot;
    uint8_t byteValue;
    bool endOfMessage;
    uint8_t length;
    uint8_t bytes[CEC_MAX_FRAME_BYTES];
    uint32_t edgeAt;
};

struct RiScannerState {
    bool previousLevel;
    bool receiving;
    bool waitingForFirstBit;
    uint8_t bitCount;
    uint16_t command;
    uint32_t edgeAt;
};

CecScannerState cecScanner;
RiScannerState riScanner;

void printHexByte(uint8_t value)
{
    if (value < 0x10) Serial.print('0');
    Serial.print(value, HEX);
}

void printCecFrame(bool acknowledged)
{
    Serial.print("CEC RX:");
    for (uint8_t index = 0; index < cecScanner.length; ++index) {
        Serial.print(' ');
        printHexByte(cecScanner.bytes[index]);
    }
    Serial.println(acknowledged ? "  ACK" : "  NACK");
}

void pollCecScanner()
{
    const bool level = digitalReadFast(CEC_PIN);
    if (level == cecScanner.previousLevel) {
        if (cecScanner.receiving && micros() - cecScanner.edgeAt > 5000) {
            cecScanner.receiving = false;
        }
        return;
    }

    const uint32_t now = micros();
    const uint32_t pulseUs = now - cecScanner.edgeAt;
    cecScanner.edgeAt = now;
    cecScanner.previousLevel = level;

    if (!level) {
        return;
    }

    if (pulseUs >= 3000 && pulseUs <= 4300) {
        cecScanner.receiving = true;
        cecScanner.slot = 0;
        cecScanner.byteValue = 0;
        cecScanner.endOfMessage = false;
        cecScanner.length = 0;
        return;
    }

    if (!cecScanner.receiving || pulseUs < 350 || pulseUs > 1900) {
        cecScanner.receiving = false;
        return;
    }

    const bool bitValue = pulseUs < 1050;
    if (cecScanner.slot < 8) {
        cecScanner.byteValue = (cecScanner.byteValue << 1) | bitValue;
    } else if (cecScanner.slot == 8) {
        cecScanner.endOfMessage = bitValue;
    } else {
        if (cecScanner.length >= CEC_MAX_FRAME_BYTES) {
            cecScanner.receiving = false;
            return;
        }

        cecScanner.bytes[cecScanner.length++] = cecScanner.byteValue;
        if (cecScanner.endOfMessage) {
            printCecFrame(!bitValue);
            cecScanner.receiving = false;
            return;
        }

        cecScanner.slot = 0;
        cecScanner.byteValue = 0;
        return;
    }

    ++cecScanner.slot;
}

void printRiCommand(uint16_t command)
{
    Serial.print("RI RX: 0x");
    if (command < 0x100) Serial.print('0');
    if (command < 0x010) Serial.print('0');
    Serial.println(command, HEX);
}

void pollRiScanner()
{
    const bool level = digitalReadFast(RI_SCAN_PIN);
    if (level == riScanner.previousLevel) {
        if (riScanner.receiving && micros() - riScanner.edgeAt > 5000) {
            riScanner.receiving = false;
        }
        return;
    }

    const uint32_t now = micros();
    const uint32_t pulseUs = now - riScanner.edgeAt;
    riScanner.edgeAt = now;
    riScanner.previousLevel = level;

    if (!level) {
        if (pulseUs >= 2500 && pulseUs <= 3500) {
            riScanner.receiving = true;
            riScanner.waitingForFirstBit = true;
            riScanner.bitCount = 0;
            riScanner.command = 0;
        } else if (riScanner.receiving && riScanner.bitCount == 12 &&
                   pulseUs >= 700 && pulseUs <= 1300) {
            printRiCommand(riScanner.command);
            riScanner.receiving = false;
        }
        return;
    }

    if (!riScanner.receiving) {
        return;
    }

    if (riScanner.waitingForFirstBit) {
        if (pulseUs >= 700 && pulseUs <= 1300) {
            riScanner.waitingForFirstBit = false;
        } else {
            riScanner.receiving = false;
        }
        return;
    }

    if (riScanner.bitCount >= 12 || pulseUs < 700 || pulseUs > 2300) {
        riScanner.receiving = false;
        return;
    }

    riScanner.command = (riScanner.command << 1) | (pulseUs >= 1500);
    ++riScanner.bitCount;
}

void pollBusScanners()
{
    pollCecScanner();
    pollRiScanner();
}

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

void printHelp()
{
    if (!Serial) {
        return;
    }

    Serial.print("Onkyo RI controller v");
    Serial.println(FIRMWARE_VERSION);
    Serial.println("Commands:");
    Serial.println("  = / -  volume up/down for VIDEO2 (0x1A2/0x1A3)");
    Serial.println("  2 / 3  generic volume up/down (0x002/0x003)");
    Serial.println("  > / <  group volume up/down for selected input");
    Serial.println("  m      mute for VIDEO2");
    Serial.println("  1 / 0  power on/off for VIDEO2");
    Serial.println("  o      experimental power off for selected input group");
    Serial.println("  c/t/d/i/v  select CD/TAPE/DVD/VIDEO3/VIDEO2");
    Serial.println("  C/T/D/I/V  power on + select corresponding input");
    Serial.println("  7/8/9  test VIDEO1/VIDEO2/VIDEO3 (0xAA2/0xAA0/0xAA1)");
    Serial.println("  CEC and RI passive scanners are always active");
    Serial.println("  h      show this help");
}

void setup()
{
    Serial.begin(115200);

    pinMode(RI_PIN, OUTPUT);
    digitalWrite(RI_PIN, LOW);
    pinMode(CEC_PIN, INPUT);
    digitalWriteFast(CEC_PIN, LOW);
    pinMode(RI_SCAN_PIN, INPUT);
    digitalWriteFast(RI_SCAN_PIN, LOW);

    cecScanner.previousLevel = digitalReadFast(CEC_PIN);
    cecScanner.edgeAt = micros();
    riScanner.previousLevel = digitalReadFast(RI_SCAN_PIN);
    riScanner.edgeAt = micros();

    printHelp();
}

void handleSerialCommand(char command)
{
    switch (command) {
        case '=':
        case '+':
            Serial.println("Volume up: 0x1A2");
            sendRI(RI_VOLUME_UP);
            break;

        case '-':
            Serial.println("Volume down: 0x1A3");
            sendRI(RI_VOLUME_DOWN);
            break;

        case '2':
            Serial.println("Generic volume up: 0x002");
            sendRI(RI_GENERIC_VOLUME_UP);
            break;

        case '3':
            Serial.println("Generic volume down: 0x003");
            sendRI(RI_GENERIC_VOLUME_DOWN);
            break;

        case '7':
            Serial.println("Test input VIDEO1: 0xAA2");
            sendRI(RI_TEST_VIDEO1);
            break;

        case '8':
            Serial.println("Test input VIDEO2: 0xAA0");
            sendRI(RI_TEST_VIDEO2);
            break;

        case '9':
            Serial.println("Test input VIDEO3: 0xAA1");
            sendRI(RI_TEST_VIDEO3);
            break;

        case '>': {
            const uint16_t groupCommand = activeInputGroup + 0x002;
            Serial.print("Group volume up: 0x");
            Serial.println(groupCommand, HEX);
            sendRI(groupCommand);
            break;
        }

        case '<': {
            const uint16_t groupCommand = activeInputGroup + 0x003;
            Serial.print("Group volume down: 0x");
            Serial.println(groupCommand, HEX);
            sendRI(groupCommand);
            break;
        }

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

        case 'o': {
            const uint16_t groupCommand = activeInputGroup + 0x00E;
            Serial.print("Group power off: 0x");
            Serial.println(groupCommand, HEX);
            sendRI(groupCommand);
            break;
        }

        case 'c':
            Serial.println("Input: CD");
            sendRI(RI_INPUT_CD);
            activeInputGroup = RI_INPUT_CD;
            break;

        case 't':
            Serial.println("Input: TAPE");
            sendRI(RI_INPUT_TAPE);
            activeInputGroup = RI_INPUT_TAPE;
            break;

        case 'd':
            Serial.println("Input: DVD");
            sendRI(RI_INPUT_DVD);
            activeInputGroup = RI_INPUT_DVD;
            break;

        case 'i':
            Serial.println("Input: HDD/VIDEO3");
            sendRI(RI_INPUT_HDD);
            activeInputGroup = RI_INPUT_HDD;
            break;

        case 'v':
            Serial.println("Input: VIDEO2");
            sendRI(RI_INPUT_VIDEO2);
            activeInputGroup = RI_INPUT_VIDEO2;
            break;

        case 'C':
            Serial.println("Power ON + input: CD");
            sendRI(RI_POWER_ON_CD);
            activeInputGroup = RI_INPUT_CD;
            break;

        case 'T':
            Serial.println("Power ON + input: TAPE");
            sendRI(RI_POWER_ON_TAPE);
            activeInputGroup = RI_INPUT_TAPE;
            break;

        case 'D':
            Serial.println("Power ON + input: DVD");
            sendRI(RI_POWER_ON_DVD);
            activeInputGroup = RI_INPUT_DVD;
            break;

        case 'I':
            Serial.println("Power ON + input: HDD/VIDEO3");
            sendRI(RI_POWER_ON_HDD);
            activeInputGroup = RI_INPUT_HDD;
            break;

        case 'V':
            Serial.println("Power ON + input: VIDEO2");
            sendRI(RI_POWER_ON_VIDEO2);
            activeInputGroup = RI_INPUT_VIDEO2;
            break;

        case 'h':
            printHelp();
            break;
    }
}

void loop()
{
    pollBusScanners();

    if (Serial.available()) {
        handleSerialCommand(Serial.read());
    }
}

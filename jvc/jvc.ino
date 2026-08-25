#include <Arduino.h>

// JVC RX-950V infrared-control starter for Teensy++ 2.0.
// Connect a 940 nm IR LED through a 180-220 ohm resistor.
constexpr uint8_t IR_LED_PIN = LED_BUILTIN;

// JVC uses a 37.9 kHz carrier with approximately 1/3 duty cycle.
constexpr uint16_t IR_PERIOD_US = 26;
constexpr uint16_t IR_HIGH_US = 9;
constexpr uint16_t IR_LOW_US = 17;

constexpr uint16_t JVC_HEADER_MARK_US = 8440;
constexpr uint16_t JVC_HEADER_SPACE_US = 4220;
constexpr uint16_t JVC_BIT_MARK_US = 527;
constexpr uint16_t JVC_ZERO_SPACE_US = 528;
constexpr uint16_t JVC_ONE_SPACE_US = 1583;
constexpr uint32_t JVC_WORD_CYCLE_US = 46420;
constexpr uint8_t JVC_NORMAL_WORDS = 2;
constexpr uint8_t APPLE_TV_LEARN_WORDS = 70; // Approximately 3.3 seconds.

// Published JVC receiver codes. Test them on the RX-950V before adding more
// commands: an open command table for the original RM-SR950 remote was not
// found. JVC frames are sent address first, MSB first.
constexpr uint8_t JVC_RECEIVER_ADDRESS = 0xC5;
constexpr uint8_t JVC_POWER_ON = 0xB8;
constexpr uint8_t JVC_POWER_OFF = 0x58;
constexpr uint8_t JVC_POWER_TOGGLE = 0xE8;
constexpr uint8_t JVC_VOLUME_UP = 0x78;
constexpr uint8_t JVC_VOLUME_DOWN = 0xF8;
constexpr uint8_t JVC_MUTE = 0x38;

constexpr uint8_t JVC_INPUT_CD = 0xBC;
constexpr uint8_t JVC_INPUT_FM_AM = 0xD0;
constexpr uint8_t JVC_INPUT_DVD = 0xC2;
constexpr uint8_t JVC_INPUT_TV_DBS = 0x08;
constexpr uint8_t JVC_INPUT_VIDEO = 0x48;
constexpr uint8_t JVC_INPUT_TAPE = 0xFC;
constexpr uint8_t JVC_INPUT_VCR2 = 0xE2;
constexpr uint8_t JVC_INPUT_PHONO = 0x3C;

// Menu/navigation codes use a second JVC address. They are taken from the
// RM-SR884U command set and are experimental on the older RX-950V/RM-SR950.
constexpr uint8_t JVC_MENU_ADDRESS = 0xF5;
constexpr uint8_t JVC_MENU_SET = 0x9E;
constexpr uint8_t JVC_MENU_UP = 0x0E;
constexpr uint8_t JVC_MENU_DOWN = 0x8E;
constexpr uint8_t JVC_MENU_LEFT = 0xCE;
constexpr uint8_t JVC_MENU_RIGHT = 0x4E;
constexpr uint8_t JVC_MENU_EXIT = 0x1E;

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

void writeIrSpace(uint32_t durationUs)
{
    digitalWriteFast(IR_LED_PIN, LOW);
    delayMicroseconds(durationUs);
}

void writeJvcWord(uint8_t address, uint8_t command)
{
    uint8_t oneBits = 0;

    for (int8_t bit = 7; bit >= 0; --bit) {
        const bool value = address & (1U << bit);
        writeIrMark(JVC_BIT_MARK_US);
        writeIrSpace(value ? JVC_ONE_SPACE_US : JVC_ZERO_SPACE_US);
        oneBits += value;
    }

    for (int8_t bit = 7; bit >= 0; --bit) {
        const bool value = command & (1U << bit);
        writeIrMark(JVC_BIT_MARK_US);
        writeIrSpace(value ? JVC_ONE_SPACE_US : JVC_ZERO_SPACE_US);
        oneBits += value;
    }

    writeIrMark(JVC_BIT_MARK_US);

    // The interval from the start of one 16-bit word to the next is 46.42 ms.
    const uint32_t wordDurationUs =
        16UL * (JVC_BIT_MARK_US + JVC_ZERO_SPACE_US) +
        static_cast<uint32_t>(oneBits) *
            (JVC_ONE_SPACE_US - JVC_ZERO_SPACE_US) +
        JVC_BIT_MARK_US;
    writeIrSpace(JVC_WORD_CYCLE_US - wordDurationUs);
}

void sendJvcCommand(uint8_t address, uint8_t command, uint8_t wordCount)
{
    // JVC receivers check that consecutive words match. A held button keeps
    // sending words at 46.42 ms intervals; the header appears only once.
    writeIrMark(JVC_HEADER_MARK_US);
    writeIrSpace(JVC_HEADER_SPACE_US);

    for (uint8_t word = 0; word < wordCount; ++word) {
        writeJvcWord(address, command);
    }
}

void printHexByte(uint8_t value)
{
    if (value < 0x10) {
        Serial.print('0');
    }
    Serial.print(value, HEX);
}

void sendCommand(const char *name, uint8_t address, uint8_t command)
{
    // Send IR before USB logging so Serial cannot disturb signal timing.
    sendJvcCommand(address, command, JVC_NORMAL_WORDS);

    if (Serial) {
        Serial.print(name);
        Serial.print(": 0x");
        printHexByte(address);
        printHexByte(command);
        Serial.println();
    }
}

void sendAppleTvLearningCommand(const char *name, uint8_t command)
{
    // Apple TV asks the user to hold each source-remote button until its
    // progress bar fills, so transmit one continuous JVC button hold.
    sendJvcCommand(
        JVC_RECEIVER_ADDRESS, command, APPLE_TV_LEARN_WORDS);

    if (Serial) {
        Serial.print("Apple TV learn ");
        Serial.print(name);
        Serial.print(": 0x");
        printHexByte(JVC_RECEIVER_ADDRESS);
        printHexByte(command);
        Serial.println(" (3.3 s)");
    }
}

void printHelp()
{
    if (!Serial) {
        return;
    }

    Serial.println("JVC RX-950V IR commands:");
    Serial.println("  1  power on");
    Serial.println("  0  power off");
    Serial.println("  p  power toggle");
    Serial.println("  = / -  volume up / down");
    Serial.println("  m  mute");
    Serial.println("  U / D / M  hold volume up/down/mute for Apple TV");
    Serial.println("  c/t/d/a/v/e/r/x  select input");
    Serial.println("  9  settings/set (experimental)");
    Serial.println("  8/2/4/6  up/down/left/right (experimental)");
    Serial.println("  5/7  set/exit (experimental)");
    Serial.println("  h  show this help");
}

void handleSerialCommand(char command)
{
    switch (command) {
        case '1':
            sendCommand("Power ON", JVC_RECEIVER_ADDRESS, JVC_POWER_ON);
            break;

        case '0':
            sendCommand("Power OFF", JVC_RECEIVER_ADDRESS, JVC_POWER_OFF);
            break;

        case 'p':
            sendCommand(
                "Power toggle", JVC_RECEIVER_ADDRESS, JVC_POWER_TOGGLE);
            break;

        case '=':
            sendCommand("Volume up", JVC_RECEIVER_ADDRESS, JVC_VOLUME_UP);
            break;

        case '-':
            sendCommand("Volume down", JVC_RECEIVER_ADDRESS, JVC_VOLUME_DOWN);
            break;

        case 'm':
            sendCommand("Mute", JVC_RECEIVER_ADDRESS, JVC_MUTE);
            break;

        case 'U':
            sendAppleTvLearningCommand("Volume up", JVC_VOLUME_UP);
            break;

        case 'D':
            sendAppleTvLearningCommand("Volume down", JVC_VOLUME_DOWN);
            break;

        case 'M':
            sendAppleTvLearningCommand("Mute", JVC_MUTE);
            break;

        case 'c':
            sendCommand("Input CD", JVC_RECEIVER_ADDRESS, JVC_INPUT_CD);
            break;

        case 't':
            sendCommand(
                "Input FM/AM", JVC_RECEIVER_ADDRESS, JVC_INPUT_FM_AM);
            break;

        case 'd':
            sendCommand("Input DVD", JVC_RECEIVER_ADDRESS, JVC_INPUT_DVD);
            break;

        case 'a':
            sendCommand(
                "Input TV/DBS", JVC_RECEIVER_ADDRESS, JVC_INPUT_TV_DBS);
            break;

        case 'v':
            sendCommand("Input Video", JVC_RECEIVER_ADDRESS, JVC_INPUT_VIDEO);
            break;

        case 'e':
            sendCommand("Input Tape", JVC_RECEIVER_ADDRESS, JVC_INPUT_TAPE);
            break;

        case 'r':
            sendCommand("Input VCR2", JVC_RECEIVER_ADDRESS, JVC_INPUT_VCR2);
            break;

        case 'x':
            sendCommand("Input Phono", JVC_RECEIVER_ADDRESS, JVC_INPUT_PHONO);
            break;

        case '9':
        case '5':
            sendCommand("Settings/Set", JVC_MENU_ADDRESS, JVC_MENU_SET);
            break;

        case '8':
            sendCommand("Up", JVC_MENU_ADDRESS, JVC_MENU_UP);
            break;

        case '2':
            sendCommand("Down", JVC_MENU_ADDRESS, JVC_MENU_DOWN);
            break;

        case '4':
            sendCommand("Left", JVC_MENU_ADDRESS, JVC_MENU_LEFT);
            break;

        case '6':
            sendCommand("Right", JVC_MENU_ADDRESS, JVC_MENU_RIGHT);
            break;

        case '7':
            sendCommand("Exit", JVC_MENU_ADDRESS, JVC_MENU_EXIT);
            break;

        case 'h':
            printHelp();
            break;
    }
}

void setup()
{
    digitalWriteFast(IR_LED_PIN, LOW);
    pinMode(IR_LED_PIN, OUTPUT);

    Serial.begin(115200);
    printHelp();
}

void loop()
{
    if (Serial.available()) {
        handleSerialCommand(Serial.read());
    }
}

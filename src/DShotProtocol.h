#ifndef DSHOT_PROTOCOL_H
#define DSHOT_PROTOCOL_H

// Protocol level helpers shared by the analyzer, the results formatter and the simulator.

#include <LogicPublicTypes.h>

namespace DShot
{
    // Frame::mType
    enum FrameType
    {
        FRAME_COMMAND = 0,  // 16 bit frame flight controller -> ESC
        FRAME_TELEMETRY = 1 // 21 bit GCR frame ESC -> flight controller (bidirectional DShot only)
    };

    // Frame::mFlags (low 6 bits are free for the analyzer)
    enum FrameFlags
    {
        FLAG_CRC_ERROR = 1 << 0,
        FLAG_GCR_ERROR = 1 << 1
    };

    const U32 COMMAND_BITS = 16;
    const U32 TELEMETRY_BITS = 21;

    // High time of a bit as a fraction of the bit period: 0 = 37.5 %, 1 = 75 %.
    const double BIT0_DUTY = 0.375;
    const double BIT1_DUTY = 0.75;
    const double BIT_THRESHOLD = ( BIT0_DUTY + BIT1_DUTY ) / 2.0;

    // The ESC answers with 5/4 of the command bit rate.
    const double TELEMETRY_RATE_FACTOR = 5.0 / 4.0;
    // Nominal turnaround time between command frame and the answer.
    const double TELEMETRY_GAP_S = 30e-6;

    // Checksum over the 12 data bits. Bidirectional DShot inverts it.
    inline U8 Crc( U16 data12, bool inverted )
    {
        U8 crc = U8( ( data12 ^ ( data12 >> 4 ) ^ ( data12 >> 8 ) ) & 0x0F );
        return inverted ? U8( ~crc & 0x0F ) : crc;
    }

    inline U16 BuildFrame( U16 throttle11, bool telemetry_request, bool inverted )
    {
        U16 data12 = U16( ( ( throttle11 & 0x7FF ) << 1 ) | ( telemetry_request ? 1 : 0 ) );
        return U16( ( data12 << 4 ) | Crc( data12, inverted ) );
    }

    const U8 GCR_INVALID = 0xFF;

    inline U8 GcrDecodeNibble( U8 code5 )
    {
        static const U8 table[ 32 ] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 9,    10,   11,   0xFF, 13,   14,   15,
                                        0xFF, 0xFF, 2,    3,    0xFF, 5,    6,    7,    0xFF, 0,    8,    1,    0xFF, 4,    12,   0xFF };
        return table[ code5 & 0x1F ];
    }

    inline U8 GcrEncodeNibble( U8 nibble )
    {
        static const U8 table[ 16 ] = { 0x19, 0x1B, 0x12, 0x13, 0x1D, 0x15, 0x16, 0x17, 0x1A, 0x09, 0x0A, 0x0B, 0x1E, 0x0D, 0x0E, 0x0F };
        return table[ nibble & 0x0F ];
    }

    // 21 sampled line levels (first bit in bit 20) -> 16 bit telemetry word. Returns false on an invalid GCR symbol.
    inline bool GcrDecode( U32 line21, U16& value16 )
    {
        U32 gcr = ( line21 ^ ( line21 >> 1 ) ) & 0xFFFFF;
        value16 = 0;
        for( int shift = 15; shift >= 0; shift -= 5 )
        {
            U8 nibble = GcrDecodeNibble( U8( gcr >> shift ) );
            if( nibble == GCR_INVALID )
                return false;
            value16 = U16( ( value16 << 4 ) | nibble );
        }
        return true;
    }

    // 16 bit telemetry word -> 20 bit GCR word (a set bit means "toggle the line").
    inline U32 GcrEncode( U16 value16 )
    {
        U32 gcr = 0;
        for( int shift = 12; shift >= 0; shift -= 4 )
            gcr = ( gcr << 5 ) | GcrEncodeNibble( U8( value16 >> shift ) );
        return gcr;
    }

    enum TelemetryKind
    {
        TELEM_ERPM = 0,
        TELEM_TEMPERATURE = 1, // degrees C
        TELEM_VOLTAGE = 2,     // 0.25 V per step
        TELEM_CURRENT = 3,     // 1 A per step
        TELEM_DEBUG1 = 4,
        TELEM_DEBUG2 = 5,
        TELEM_STRESS = 6,
        TELEM_STATUS = 7
    };

    struct Telemetry
    {
        TelemetryKind kind;
        U32 period_us; // eRPM frames only, 0 = motor stopped
        U32 erpm;      // eRPM frames only
        U32 raw;       // extended telemetry: 8 bit payload
        double value;  // extended telemetry: scaled payload
    };

    inline Telemetry DecodeTelemetry( U16 data12, bool decode_edt )
    {
        Telemetry t;
        t.kind = TELEM_ERPM;
        t.period_us = 0;
        t.erpm = 0;
        t.raw = 0;
        t.value = 0.0;

        U32 exponent = ( data12 >> 9 ) & 0x7;
        U32 mantissa = data12 & 0x1FF;

        // Extended DShot Telemetry: eRPM frames are normalised so that bit 8 is set whenever the
        // exponent is not zero, which leaves the combinations with bit 8 cleared for other data.
        if( decode_edt && exponent != 0 && ( data12 & 0x100 ) == 0 )
        {
            t.kind = TelemetryKind( exponent );
            t.raw = data12 & 0xFF;
            t.value = ( t.kind == TELEM_VOLTAGE ) ? t.raw * 0.25 : double( t.raw );
            return t;
        }

        if( data12 != 0xFFF ) // 0xFFF = motor not spinning
        {
            t.period_us = mantissa << exponent;
            if( t.period_us != 0 )
                t.erpm = U32( ( 60000000ull + t.period_us / 2 ) / t.period_us );
        }
        return t;
    }

    inline const char* TelemetryKindName( TelemetryKind kind )
    {
        switch( kind )
        {
        case TELEM_ERPM:
            return "eRPM";
        case TELEM_TEMPERATURE:
            return "Temperature";
        case TELEM_VOLTAGE:
            return "Voltage";
        case TELEM_CURRENT:
            return "Current";
        case TELEM_DEBUG1:
            return "Debug 1";
        case TELEM_DEBUG2:
            return "Debug 2";
        case TELEM_STRESS:
            return "Stress level";
        case TELEM_STATUS:
            return "Status";
        }
        return "?";
    }

    inline const char* TelemetryKindUnit( TelemetryKind kind )
    {
        switch( kind )
        {
        case TELEM_TEMPERATURE:
            return " C";
        case TELEM_VOLTAGE:
            return " V";
        case TELEM_CURRENT:
            return " A";
        default:
            return "";
        }
    }

    const U16 THROTTLE_MIN = 48;
    const U16 THROTTLE_MAX = 2047;

    // Names of the special commands (throttle values 0..47). Returns NULL for unassigned ones.
    inline const char* CommandName( U16 throttle11 )
    {
        switch( throttle11 )
        {
        case 0:
            return "MOTOR_STOP";
        case 1:
            return "BEEP1";
        case 2:
            return "BEEP2";
        case 3:
            return "BEEP3";
        case 4:
            return "BEEP4";
        case 5:
            return "BEEP5";
        case 6:
            return "ESC_INFO";
        case 7:
            return "SPIN_DIRECTION_1";
        case 8:
            return "SPIN_DIRECTION_2";
        case 9:
            return "3D_MODE_OFF";
        case 10:
            return "3D_MODE_ON";
        case 11:
            return "SETTINGS_REQUEST";
        case 12:
            return "SAVE_SETTINGS";
        case 13:
            return "EXTENDED_TELEMETRY_ENABLE";
        case 14:
            return "EXTENDED_TELEMETRY_DISABLE";
        case 20:
            return "SPIN_DIRECTION_NORMAL";
        case 21:
            return "SPIN_DIRECTION_REVERSED";
        case 22:
            return "LED0_ON";
        case 23:
            return "LED1_ON";
        case 24:
            return "LED2_ON";
        case 25:
            return "LED3_ON";
        case 26:
            return "LED0_OFF";
        case 27:
            return "LED1_OFF";
        case 28:
            return "LED2_OFF";
        case 29:
            return "LED3_OFF";
        case 30:
            return "AUDIO_STREAM_MODE";
        case 31:
            return "SILENT_MODE";
        case 32:
            return "SIGNAL_LINE_TELEMETRY_DISABLE";
        case 33:
            return "SIGNAL_LINE_TELEMETRY_ENABLE";
        case 34:
            return "SIGNAL_LINE_CONTINUOUS_ERPM_TELEMETRY";
        case 35:
            return "SIGNAL_LINE_CONTINUOUS_ERPM_PERIOD_TELEMETRY";
        case 42:
            return "SIGNAL_LINE_TEMPERATURE_TELEMETRY";
        case 43:
            return "SIGNAL_LINE_VOLTAGE_TELEMETRY";
        case 44:
            return "SIGNAL_LINE_CURRENT_TELEMETRY";
        case 45:
            return "SIGNAL_LINE_CONSUMPTION_TELEMETRY";
        case 46:
            return "SIGNAL_LINE_ERPM_TELEMETRY";
        case 47:
            return "SIGNAL_LINE_ERPM_PERIOD_TELEMETRY";
        default:
            return 0;
        }
    }
}

#endif // DSHOT_PROTOCOL_H

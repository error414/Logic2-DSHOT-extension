#include "DShotAnalyzerResults.h"
#include "DShotAnalyzer.h"
#include "DShotAnalyzerSettings.h"
#include "DShotProtocol.h"

#include <AnalyzerHelpers.h>
#include <cstdio>
#include <fstream>

DShotAnalyzerResults::DShotAnalyzerResults( DShotAnalyzer* analyzer, DShotAnalyzerSettings* settings )
    : AnalyzerResults(), mSettings( settings ), mAnalyzer( analyzer )
{
}

DShotAnalyzerResults::~DShotAnalyzerResults()
{
}

std::string DShotAnalyzerResults::Describe( const Frame& frame, Detail detail ) const
{
    char text[ 160 ];
    text[ 0 ] = 0;
    const U16 value = U16( frame.mData1 );
    const U16 data12 = U16( value >> 4 );
    std::string result;

    if( frame.mType == DShot::FRAME_COMMAND )
    {
        const U16 throttle = U16( data12 >> 1 );
        const bool telemetry_request = ( data12 & 1 ) != 0;

        if( throttle >= DShot::THROTTLE_MIN )
        {
            double percent = 100.0 * ( throttle - DShot::THROTTLE_MIN ) / double( DShot::THROTTLE_MAX - DShot::THROTTLE_MIN );
            if( detail == DETAIL_SHORT )
                snprintf( text, sizeof( text ), "%u", throttle );
            else if( detail == DETAIL_MEDIUM )
                snprintf( text, sizeof( text ), "Thr %u", throttle );
            else
                snprintf( text, sizeof( text ), "Throttle %u (%.1f %%)", throttle, percent );
        }
        else
        {
            const char* name = DShot::CommandName( throttle );
            if( detail == DETAIL_SHORT )
                snprintf( text, sizeof( text ), "C%u", throttle );
            else if( detail == DETAIL_MEDIUM || name == 0 )
                snprintf( text, sizeof( text ), "CMD %u", throttle );
            else
                snprintf( text, sizeof( text ), "CMD %u %s", throttle, name );
        }
        result = text;

        if( telemetry_request && detail != DETAIL_SHORT )
            result += detail == DETAIL_FULL ? ", telemetry request" : " T";
    }
    else
    {
        if( frame.mFlags & DShot::FLAG_GCR_ERROR )
        {
            if( detail == DETAIL_SHORT )
                return "ERR";
            if( detail == DETAIL_MEDIUM )
                return "GCR error";
            snprintf( text, sizeof( text ), "Invalid GCR code (line bits 0x%06X)", U32( frame.mData2 ) );
            return text;
        }

        DShot::Telemetry telemetry = DShot::DecodeTelemetry( data12, mSettings->mDecodeEdt );
        if( telemetry.kind == DShot::TELEM_ERPM )
        {
            U32 rpm = telemetry.erpm * 2 / mSettings->mMotorPoles;
            if( detail == DETAIL_SHORT )
                snprintf( text, sizeof( text ), "%u", telemetry.erpm );
            else if( detail == DETAIL_MEDIUM )
                snprintf( text, sizeof( text ), "eRPM %u", telemetry.erpm );
            else if( telemetry.erpm == 0 )
                snprintf( text, sizeof( text ), "eRPM 0 (motor stopped)" );
            else
                snprintf( text, sizeof( text ), "eRPM %u (RPM %u, period %u us)", telemetry.erpm, rpm, telemetry.period_us );
        }
        else
        {
            const char* unit = DShot::TelemetryKindUnit( telemetry.kind );
            if( detail == DETAIL_SHORT )
                snprintf( text, sizeof( text ), "%g%s", telemetry.value, unit );
            else
                snprintf( text, sizeof( text ), "%s %g%s", DShot::TelemetryKindName( telemetry.kind ), telemetry.value, unit );
        }
        result = text;
    }

    if( frame.mFlags & DShot::FLAG_CRC_ERROR )
        result += detail == DETAIL_SHORT ? " !" : ", CRC: failed";
    else if( detail != DETAIL_SHORT )
        result += ", CRC: pass";

    return result;
}

void DShotAnalyzerResults::GenerateBubbleText( U64 frame_index, Channel& /*channel*/, DisplayBase /*display_base*/ )
{
    ClearResultStrings();
    Frame frame = GetFrame( frame_index );

    AddResultString( Describe( frame, DETAIL_SHORT ).c_str() );
    AddResultString( Describe( frame, DETAIL_MEDIUM ).c_str() );
    AddResultString( Describe( frame, DETAIL_FULL ).c_str() );
}

void DShotAnalyzerResults::GenerateExportFile( const char* file, DisplayBase /*display_base*/, U32 /*export_type_user_id*/ )
{
    std::ofstream file_stream( file, std::ios::out );

    U64 trigger_sample = mAnalyzer->GetTriggerSample();
    U32 sample_rate = mAnalyzer->GetSampleRate();

    file_stream << "Time [s],Type,Raw,CRC OK,Description" << std::endl;

    U64 num_frames = GetNumFrames();
    for( U64 i = 0; i < num_frames; i++ )
    {
        Frame frame = GetFrame( i );

        char time_str[ 128 ];
        AnalyzerHelpers::GetTimeString( frame.mStartingSampleInclusive, trigger_sample, sample_rate, time_str, 128 );

        char raw_str[ 32 ];
        if( frame.mFlags & DShot::FLAG_GCR_ERROR )
            snprintf( raw_str, sizeof( raw_str ), "0x%06X", U32( frame.mData2 ) );
        else
            snprintf( raw_str, sizeof( raw_str ), "0x%04X", U32( frame.mData1 ) );

        const bool error = ( frame.mFlags & ( DShot::FLAG_CRC_ERROR | DShot::FLAG_GCR_ERROR ) ) != 0;

        file_stream << time_str << "," << ( frame.mType == DShot::FRAME_COMMAND ? "command" : "telemetry" ) << "," << raw_str << ","
                    << ( error ? "0" : "1" ) << ",\"" << Describe( frame, DETAIL_FULL ) << "\"" << std::endl;

        if( UpdateExportProgressAndCheckForCancel( i, num_frames ) == true )
        {
            file_stream.close();
            return;
        }
    }

    file_stream.close();
}

void DShotAnalyzerResults::GenerateFrameTabularText( U64 frame_index, DisplayBase /*display_base*/ )
{
#ifdef SUPPORTS_PROTOCOL_SEARCH
    Frame frame = GetFrame( frame_index );
    ClearTabularText();
    AddTabularText( Describe( frame, DETAIL_FULL ).c_str() );
#endif
}

void DShotAnalyzerResults::GeneratePacketTabularText( U64 /*packet_id*/, DisplayBase /*display_base*/ )
{
    // not supported
}

void DShotAnalyzerResults::GenerateTransactionTabularText( U64 /*transaction_id*/, DisplayBase /*display_base*/ )
{
    // not supported
}

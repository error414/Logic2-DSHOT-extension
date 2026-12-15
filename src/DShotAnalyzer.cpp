#include "DShotAnalyzer.h"
#include "DShotProtocol.h"

#include <AnalyzerChannelData.h>
#include <cmath>
#include <cstdio>

namespace
{
    // A leading edge only starts a command frame when the line was idle for at least this many bit periods.
    // Longer than any gap inside a command frame (< 1 bit) or inside a telemetry answer (<= 2.4 bits),
    // shorter than the turnaround time before the answer (30 us = 4.5 bits at DShot150).
    const double MIN_IDLE_BITS = 3.0;

    // Tolerances of the command frame timing, as fractions of the bit period.
    const double MIN_PULSE = 0.15;
    const double MIN_PERIOD = 0.7;
    const double MAX_PERIOD = 1.3;

    // Position of the telemetry request bit in the command frame (0 = first transmitted bit).
    const U32 TELEMETRY_REQUEST_BIT = 11;

    // The answer of the ESC has to start within this time after the end of the command frame.
    const double TELEMETRY_WINDOW_S = 2.0 * DShot::TELEMETRY_GAP_S;

    // Logic 2 shows integer columns in the selected radix (hex by default). Physical values are sent as
    // text, so that they are always decimal.
    void AddDecimal( FrameV2& frame, const char* key, U32 value )
    {
        char text[ 16 ];
        snprintf( text, sizeof( text ), "%u", value );
        frame.AddString( key, text );
    }
}

DShotAnalyzer::DShotAnalyzer()
    : Analyzer2(),
      mSerial( 0 ),
      mSimulationInitialized( false ),
      mSampleRateHz( 0 ),
      mSamplesPerBit( 0.0 ),
      mSamplesPerTelemetryBit( 0.0 ),
      mIdleSince( 0 )
{
    SetAnalyzerSettings( &mSettings );
    UseFrameV2();
}

DShotAnalyzer::~DShotAnalyzer()
{
    KillThread();
}

void DShotAnalyzer::SetupResults()
{
    mResults.reset( new DShotAnalyzerResults( this, &mSettings ) );
    SetAnalyzerResults( mResults.get() );
    mResults->AddChannelBubblesWillAppearOn( mSettings.mInputChannel );
}

U32 DShotAnalyzer::ToSamples( double samples )
{
    double rounded = std::ceil( samples );
    return rounded < 1.0 ? 1 : U32( rounded );
}

void DShotAnalyzer::WorkerThread()
{
    mSampleRateHz = GetSampleRate();
    mSerial = GetAnalyzerChannelData( mSettings.mInputChannel );

    mSamplesPerBit = double( mSampleRateHz ) / ( mSettings.mBitRate * 1000.0 );
    mSamplesPerTelemetryBit = mSamplesPerBit / DShot::TELEMETRY_RATE_FACTOR;

    const bool bidirectional = mSettings.mBidirectional;
    const BitState idle_state = bidirectional ? BIT_HIGH : BIT_LOW;
    const double min_idle_samples = MIN_IDLE_BITS * mSamplesPerBit;
    const U32 telemetry_window = ToSamples( TELEMETRY_WINDOW_S * mSampleRateHz + mSamplesPerBit );

    mIdleSince = mSerial->GetSampleNumber();

    for( ;; )
    {
        if( mSerial->GetBitState() != idle_state )
        {
            mSerial->AdvanceToNextEdge();
            mIdleSince = mSerial->GetSampleNumber();
        }

        // Leading edge of a pulse
        mSerial->AdvanceToNextEdge();
        U64 start_sample = mSerial->GetSampleNumber();

        if( double( start_sample - mIdleSince ) < min_idle_samples )
        {
            // We are in the middle of a frame (start of the capture or after a decoding error): wait for a gap.
            CheckIfThreadShouldExit();
            continue;
        }

        if( !DecodeCommandFrame( start_sample ) )
        {
            CheckIfThreadShouldExit();
            continue;
        }

        if( bidirectional && mSerial->GetBitState() == idle_state && mSerial->WouldAdvancingCauseTransition( telemetry_window ) )
        {
            mSerial->AdvanceToNextEdge();
            DecodeTelemetryFrame( mSerial->GetSampleNumber() );
        }

        CheckIfThreadShouldExit();
    }
}

bool DShotAnalyzer::DecodeCommandFrame( U64 start_sample )
{
    Channel& channel = mSettings.mInputChannel;
    const double threshold = mSamplesPerBit * DShot::BIT_THRESHOLD;

    U64 bit_start = start_sample;
    U64 bit_starts[ DShot::COMMAND_BITS ];
    bool bits[ DShot::COMMAND_BITS ];
    U32 bit_count = 0;
    bool failed = false;
    U64 error_sample = 0; // where the signal stopped looking like a command frame

    while( bit_count < DShot::COMMAND_BITS )
    {
        // Trailing edge: the pulse is always shorter than a bit period.
        if( !mSerial->WouldAdvancingCauseTransition( ToSamples( mSamplesPerBit ) ) )
        {
            failed = true;
            error_sample = bit_start;
            break;
        }
        mSerial->AdvanceToNextEdge();
        U64 trailing_edge = mSerial->GetSampleNumber();
        mIdleSince = trailing_edge;

        double pulse = double( trailing_edge - bit_start );
        if( pulse < mSamplesPerBit * MIN_PULSE )
        {
            failed = true;
            error_sample = bit_start;
            break;
        }

        bit_starts[ bit_count ] = bit_start;
        bits[ bit_count ] = pulse > threshold;
        bit_count++;

        if( bit_count == DShot::COMMAND_BITS )
            break;

        // Leading edge of the next bit
        U64 latest = bit_start + ToSamples( mSamplesPerBit * MAX_PERIOD );
        if( latest <= trailing_edge || !mSerial->WouldAdvancingCauseTransition( U32( latest - trailing_edge ) ) )
        {
            // The frame ended early: mark the place where the next bit should have started.
            failed = true;
            error_sample = bit_start + ToSamples( mSamplesPerBit );
            if( error_sample > mSerial->GetSampleNumber() )
                mSerial->AdvanceToAbsPosition( error_sample );
            else
                error_sample = mSerial->GetSampleNumber();
            break;
        }
        mSerial->AdvanceToNextEdge();
        U64 next_start = mSerial->GetSampleNumber();
        if( double( next_start - bit_start ) < mSamplesPerBit * MIN_PERIOD )
        {
            failed = true;
            error_sample = next_start;
            break;
        }
        bit_start = next_start;
    }

    // The frame nominally ends one bit period after the start of the last bit.
    U64 end_sample = bit_start + ToSamples( mSamplesPerBit ) - 1;
    if( !failed )
    {
        if( end_sample < mIdleSince )
            end_sample = mIdleSince;
        if( end_sample > mSerial->GetSampleNumber() )
            mSerial->AdvanceToAbsPosition( end_sample );
    }

    // Bit markers, also for the bits decoded before an error. The telemetry request bit gets an arrow.
    U16 value = 0;
    for( U32 i = 0; i < bit_count; ++i )
    {
        value = U16( ( value << 1 ) | ( bits[ i ] ? 1 : 0 ) );

        U64 position = bit_starts[ i ] + U64( threshold );
        if( failed && position >= error_sample )
            continue;

        AnalyzerResults::MarkerType marker;
        if( i == TELEMETRY_REQUEST_BIT )
            marker = bits[ i ] ? AnalyzerResults::UpArrow : AnalyzerResults::DownArrow;
        else
            marker = bits[ i ] ? AnalyzerResults::One : AnalyzerResults::Zero;
        mResults->AddMarker( position, marker, channel );
    }

    if( failed )
    {
        mResults->AddMarker( error_sample, AnalyzerResults::ErrorX, channel );
        mResults->CommitResults();
        ReportProgress( mSerial->GetSampleNumber() );
        return false;
    }

    const U16 data12 = U16( value >> 4 );
    const U16 throttle = U16( data12 >> 1 );
    const bool telemetry_request = ( data12 & 1 ) != 0;
    const U8 crc = U8( value & 0x0F );
    const bool crc_ok = crc == DShot::Crc( data12, mSettings.mBidirectional );

    Frame frame;
    frame.mStartingSampleInclusive = S64( start_sample );
    frame.mEndingSampleInclusive = S64( end_sample );
    frame.mData1 = value;
    frame.mData2 = 0;
    frame.mType = DShot::FRAME_COMMAND;
    frame.mFlags = crc_ok ? 0 : U8( DShot::FLAG_CRC_ERROR | DISPLAY_AS_ERROR_FLAG );
    mResults->AddFrame( frame );

    FrameV2 frame_v2;
    const bool is_throttle = throttle >= DShot::THROTTLE_MIN;
    const char* command_name = is_throttle ? 0 : DShot::CommandName( throttle );
    frame_v2.AddString( "kind", is_throttle ? "throttle" : "command" );
    AddDecimal( frame_v2, "value", throttle );
    if( command_name != 0 )
        frame_v2.AddString( "command", command_name );
    frame_v2.AddBoolean( "telemetry_request", telemetry_request );
    frame_v2.AddByte( "crc", crc );
    frame_v2.AddBoolean( "crc_ok", crc_ok );
    mResults->AddFrameV2( frame_v2, "command", start_sample, end_sample );

    mResults->CommitResults();
    ReportProgress( end_sample );
    return true;
}

void DShotAnalyzer::DecodeTelemetryFrame( U64 start_sample )
{
    Channel& channel = mSettings.mInputChannel;

    // The line is sampled as runs between edges, so the bit clock is resynchronised on every edge.
    // The answer starts low and the line is high again after the last bit.
    U32 line = 0;
    U32 bit_count = 0;
    BitState level = BIT_LOW;
    U64 run_start = start_sample;
    bool stuck_low = false;

    while( bit_count < DShot::TELEMETRY_BITS )
    {
        U32 remaining = DShot::TELEMETRY_BITS - bit_count;
        U32 bits;

        if( !mSerial->WouldAdvancingCauseTransition( ToSamples( ( remaining + 0.5 ) * mSamplesPerTelemetryBit ) ) )
        {
            // No more edges inside the frame: the rest of the bits have the current level.
            if( level == BIT_LOW )
            {
                stuck_low = true;
                break;
            }
            bits = remaining;
        }
        else
        {
            mSerial->AdvanceToNextEdge();
            U64 edge = mSerial->GetSampleNumber();
            bits = U32( double( edge - run_start ) / mSamplesPerTelemetryBit + 0.5 );
            if( bits < 1 )
                bits = 1;
            if( bits > remaining )
                bits = remaining;
            run_start = edge;
        }

        line <<= bits;
        if( level == BIT_HIGH )
            line |= ( 1u << bits ) - 1;
        bit_count += bits;
        level = ( level == BIT_HIGH ) ? BIT_LOW : BIT_HIGH;
    }

    if( stuck_low )
    {
        // Not an answer of an ESC. The main loop waits for the line to become idle again.
        mResults->AddMarker( start_sample, AnalyzerResults::ErrorX, channel );
        mResults->CommitResults();
        return;
    }

    U64 end_sample = start_sample + ToSamples( DShot::TELEMETRY_BITS * mSamplesPerTelemetryBit ) - 1;
    if( end_sample > mSerial->GetSampleNumber() )
        mSerial->AdvanceToAbsPosition( end_sample );
    else
        end_sample = mSerial->GetSampleNumber();
    mIdleSince = end_sample;

    for( U32 i = 0; i < DShot::TELEMETRY_BITS; ++i )
    {
        U64 position = start_sample + U64( ( i + 0.5 ) * mSamplesPerTelemetryBit );
        if( position < end_sample )
            mResults->AddMarker( position, AnalyzerResults::Dot, channel );
    }

    U16 value = 0;
    const bool gcr_ok = DShot::GcrDecode( line, value );
    const U16 data12 = U16( value >> 4 );
    const U8 crc = U8( value & 0x0F );
    const bool crc_ok = gcr_ok && crc == DShot::Crc( data12, true );

    U8 flags = 0;
    if( !gcr_ok )
        flags |= DShot::FLAG_GCR_ERROR | DISPLAY_AS_ERROR_FLAG;
    else if( !crc_ok )
        flags |= DShot::FLAG_CRC_ERROR | DISPLAY_AS_ERROR_FLAG;

    Frame frame;
    frame.mStartingSampleInclusive = S64( start_sample );
    frame.mEndingSampleInclusive = S64( end_sample );
    frame.mData1 = value;
    frame.mData2 = line;
    frame.mType = DShot::FRAME_TELEMETRY;
    frame.mFlags = flags;
    mResults->AddFrame( frame );

    FrameV2 frame_v2;
    if( !gcr_ok )
    {
        frame_v2.AddString( "kind", "GCR error" );
        frame_v2.AddInteger( "raw", line );
    }
    else
    {
        DShot::Telemetry telemetry = DShot::DecodeTelemetry( data12, mSettings.mDecodeEdt );
        frame_v2.AddString( "kind", DShot::TelemetryKindName( telemetry.kind ) );
        if( telemetry.kind == DShot::TELEM_ERPM )
        {
            AddDecimal( frame_v2, "erpm", telemetry.erpm );
            AddDecimal( frame_v2, "rpm", telemetry.erpm * 2 / mSettings.mMotorPoles );
            AddDecimal( frame_v2, "period_us", telemetry.period_us );
        }
        else
        {
            frame_v2.AddDouble( "value", telemetry.value );
        }
        frame_v2.AddByte( "crc", crc );
        frame_v2.AddBoolean( "crc_ok", crc_ok );
    }
    mResults->AddFrameV2( frame_v2, "telemetry", start_sample, end_sample );

    mResults->CommitResults();
    ReportProgress( end_sample );
}

bool DShotAnalyzer::NeedsRerun()
{
    return false;
}

U32 DShotAnalyzer::GenerateSimulationData( U64 minimum_sample_index, U32 device_sample_rate, SimulationChannelDescriptor** simulation_channels )
{
    if( !mSimulationInitialized )
    {
        mSimulationDataGenerator.Initialize( GetSimulationSampleRate(), &mSettings );
        mSimulationInitialized = true;
    }

    return mSimulationDataGenerator.GenerateSimulationData( minimum_sample_index, device_sample_rate, simulation_channels );
}

U32 DShotAnalyzer::GetMinimumSampleRateHz()
{
    // The two pulse widths differ by 3/8 of a bit; telemetry bits are 4/5 of a command bit.
    return mSettings.mBitRate * 1000 * ( mSettings.mBidirectional ? 10 : 8 );
}

const char* DShotAnalyzer::GetAnalyzerName() const
{
    return "DShot";
}

const char* GetAnalyzerName()
{
    return "DShot";
}

Analyzer* CreateAnalyzer()
{
    return new DShotAnalyzer();
}

void DestroyAnalyzer( Analyzer* analyzer )
{
    delete analyzer;
}

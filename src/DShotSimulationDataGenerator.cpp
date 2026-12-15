#include "DShotSimulationDataGenerator.h"
#include "DShotAnalyzerSettings.h"
#include "DShotProtocol.h"

#include <AnalyzerHelpers.h>

DShotSimulationDataGenerator::DShotSimulationDataGenerator()
    : mSettings( 0 ), mSimulationSampleRateHz( 0 ), mSamplesPerBit( 0.0 ), mSampleRemainder( 0.0 ), mFrameCounter( 0 )
{
}

DShotSimulationDataGenerator::~DShotSimulationDataGenerator()
{
}

void DShotSimulationDataGenerator::Initialize( U32 simulation_sample_rate, DShotAnalyzerSettings* settings )
{
    mSimulationSampleRateHz = simulation_sample_rate;
    mSettings = settings;

    mSamplesPerBit = double( simulation_sample_rate ) / ( settings->mBitRate * 1000.0 );
    mSampleRemainder = 0.0;
    mFrameCounter = 0;

    mSimulationData.SetChannel( mSettings->mInputChannel );
    mSimulationData.SetSampleRate( simulation_sample_rate );
    mSimulationData.SetInitialBitState( mSettings->mBidirectional ? BIT_HIGH : BIT_LOW );

    AdvanceBits( 40.0 );
}

U32 DShotSimulationDataGenerator::GenerateSimulationData( U64 largest_sample_requested, U32 sample_rate,
                                                          SimulationChannelDescriptor** simulation_channel )
{
    U64 adjusted_largest_sample_requested =
        AnalyzerHelpers::AdjustSimulationTargetSample( largest_sample_requested, sample_rate, mSimulationSampleRateHz );

    while( mSimulationData.GetCurrentSampleNumber() < adjusted_largest_sample_requested )
        CreateFrame();

    *simulation_channel = &mSimulationData;
    return 1;
}

void DShotSimulationDataGenerator::AdvanceBits( double bits )
{
    mSampleRemainder += bits * mSamplesPerBit;
    U32 samples = U32( mSampleRemainder );
    mSampleRemainder -= samples;
    if( samples > 0 )
        mSimulationData.Advance( samples );
}

void DShotSimulationDataGenerator::CreateFrame()
{
    const bool bidirectional = mSettings->mBidirectional;

    // A few special commands first, then a slow throttle sweep.
    U32 step = mFrameCounter % 2100;
    U16 throttle;
    if( step < 100 )
        throttle = U16( ( step / 10 ) % 2 == 0 ? 0 : step / 10 );
    else
        throttle = U16( DShot::THROTTLE_MIN + ( step - 100 ) );
    bool telemetry_request = !bidirectional && ( mFrameCounter % 32 ) == 0;

    U16 frame = DShot::BuildFrame( throttle, telemetry_request, bidirectional );

    for( int bit = 15; bit >= 0; --bit )
    {
        double duty = ( ( frame >> bit ) & 1 ) ? DShot::BIT1_DUTY : DShot::BIT0_DUTY;
        mSimulationData.Transition();
        AdvanceBits( duty );
        mSimulationData.Transition();
        AdvanceBits( 1.0 - duty );
    }

    if( bidirectional )
    {
        U16 data12;
        if( mSettings->mDecodeEdt && ( mFrameCounter % 16 ) == 8 )
            data12 = U16( ( DShot::TELEM_TEMPERATURE << 9 ) | 42 ); // 42 degrees C
        else if( mSettings->mDecodeEdt && ( mFrameCounter % 16 ) == 12 )
            data12 = U16( ( DShot::TELEM_VOLTAGE << 9 ) | 67 ); // 16.75 V
        else if( throttle < DShot::THROTTLE_MIN )
            data12 = 0xFFF; // motor stopped
        else
        {
            U32 period_us = 30000 - 14u * throttle;
            U32 exponent = 0;
            while( period_us > 0x1FF )
            {
                period_us >>= 1;
                exponent++;
            }
            data12 = U16( ( exponent << 9 ) | period_us );
        }

        // Turnaround time is fixed, independent of the bit rate.
        AdvanceBits( DShot::TELEMETRY_GAP_S * mSimulationSampleRateHz / mSamplesPerBit );
        CreateTelemetry( data12 );
    }

    AdvanceBits( bidirectional ? 20.0 : 40.0 );
    mFrameCounter++;
}

void DShotSimulationDataGenerator::CreateTelemetry( U16 data12 )
{
    const double bit = 1.0 / DShot::TELEMETRY_RATE_FACTOR; // length of a telemetry bit in command bits

    U16 value16 = U16( ( data12 << 4 ) | DShot::Crc( data12, true ) );
    U32 gcr = DShot::GcrEncode( value16 );

    // Start bit: the line goes low. Every set GCR bit toggles the line afterwards.
    mSimulationData.Transition();
    AdvanceBits( bit );
    for( int i = 19; i >= 0; --i )
    {
        if( ( gcr >> i ) & 1 )
            mSimulationData.Transition();
        AdvanceBits( bit );
    }

    if( mSimulationData.GetCurrentBitState() == BIT_LOW )
        mSimulationData.Transition();
}

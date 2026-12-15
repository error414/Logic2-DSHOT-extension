#include "DShotAnalyzerSettings.h"
#include <AnalyzerHelpers.h>

namespace
{
    const double MODE_NORMAL = 0.0;
    const double MODE_BIDIRECTIONAL = 1.0;
}

DShotAnalyzerSettings::DShotAnalyzerSettings()
    : mInputChannel( UNDEFINED_CHANNEL ), mBitRate( 600 ), mBidirectional( false ), mDecodeEdt( true ), mMotorPoles( 14 )
{
    mInputChannelInterface.SetTitleAndTooltip( "DShot", "Signal line between the flight controller and the ESC" );
    mInputChannelInterface.SetChannel( mInputChannel );

    mBitRateInterface.SetTitleAndTooltip( "Bit rate", "DShot speed used by the flight controller" );
    mBitRateInterface.AddNumber( 150, "DShot150", "150 kbit/s, 6.67 us per bit" );
    mBitRateInterface.AddNumber( 300, "DShot300", "300 kbit/s, 3.33 us per bit" );
    mBitRateInterface.AddNumber( 600, "DShot600", "600 kbit/s, 1.67 us per bit" );
    mBitRateInterface.AddNumber( 1200, "DShot1200", "1200 kbit/s, 0.83 us per bit" );
    mBitRateInterface.SetNumber( mBitRate );

    mModeInterface.SetTitleAndTooltip( "Protocol", "Bidirectional DShot idles high, inverts the checksum and the ESC answers on the same wire" );
    mModeInterface.AddNumber( MODE_NORMAL, "DShot (normal)", "Idle low, no answer from the ESC on the signal line" );
    mModeInterface.AddNumber( MODE_BIDIRECTIONAL, "Bidirectional DShot", "Idle high, inverted checksum, 21 bit GCR telemetry answer" );
    mModeInterface.SetNumber( mBidirectional ? MODE_BIDIRECTIONAL : MODE_NORMAL );

    mDecodeEdtInterface.SetTitleAndTooltip( "", "Decode temperature / voltage / current / status frames (bidirectional DShot only)" );
    mDecodeEdtInterface.SetCheckBoxText( "Decode Extended DShot Telemetry (EDT)" );
    mDecodeEdtInterface.SetValue( mDecodeEdt );

    mMotorPolesInterface.SetTitleAndTooltip( "Motor poles", "Number of magnet poles, used to convert eRPM to RPM (bidirectional DShot only)" );
    mMotorPolesInterface.SetMin( 2 );
    mMotorPolesInterface.SetMax( 100 );
    mMotorPolesInterface.SetInteger( int( mMotorPoles ) );

    AddInterface( &mInputChannelInterface );
    AddInterface( &mBitRateInterface );
    AddInterface( &mModeInterface );
    AddInterface( &mDecodeEdtInterface );
    AddInterface( &mMotorPolesInterface );

    AddExportOption( 0, "Export as text/csv file" );
    AddExportExtension( 0, "csv", "csv" );
    AddExportExtension( 0, "text", "txt" );

    ClearChannels();
    AddChannel( mInputChannel, "DShot", false );
}

DShotAnalyzerSettings::~DShotAnalyzerSettings()
{
}

bool DShotAnalyzerSettings::SetSettingsFromInterfaces()
{
    mInputChannel = mInputChannelInterface.GetChannel();
    mBitRate = U32( mBitRateInterface.GetNumber() );
    mBidirectional = mModeInterface.GetNumber() == MODE_BIDIRECTIONAL;
    mDecodeEdt = mDecodeEdtInterface.GetValue();
    mMotorPoles = U32( mMotorPolesInterface.GetInteger() );

    ClearChannels();
    AddChannel( mInputChannel, "DShot", true );

    return true;
}

void DShotAnalyzerSettings::UpdateInterfacesFromSettings()
{
    mInputChannelInterface.SetChannel( mInputChannel );
    mBitRateInterface.SetNumber( mBitRate );
    mModeInterface.SetNumber( mBidirectional ? MODE_BIDIRECTIONAL : MODE_NORMAL );
    mDecodeEdtInterface.SetValue( mDecodeEdt );
    mMotorPolesInterface.SetInteger( int( mMotorPoles ) );
}

void DShotAnalyzerSettings::LoadSettings( const char* settings )
{
    SimpleArchive text_archive;
    text_archive.SetString( settings );

    text_archive >> mInputChannel;
    text_archive >> mBitRate;
    text_archive >> mBidirectional;
    text_archive >> mDecodeEdt;
    text_archive >> mMotorPoles;

    if( mBitRate != 150 && mBitRate != 300 && mBitRate != 600 && mBitRate != 1200 )
        mBitRate = 600;
    if( mMotorPoles < 2 )
        mMotorPoles = 14;

    ClearChannels();
    AddChannel( mInputChannel, "DShot", true );

    UpdateInterfacesFromSettings();
}

const char* DShotAnalyzerSettings::SaveSettings()
{
    SimpleArchive text_archive;

    text_archive << mInputChannel;
    text_archive << mBitRate;
    text_archive << mBidirectional;
    text_archive << mDecodeEdt;
    text_archive << mMotorPoles;

    return SetReturnString( text_archive.GetString() );
}

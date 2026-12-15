#ifndef DSHOT_ANALYZER_SETTINGS_H
#define DSHOT_ANALYZER_SETTINGS_H

#include <AnalyzerSettings.h>
#include <AnalyzerTypes.h>

class DShotAnalyzerSettings : public AnalyzerSettings
{
  public:
    DShotAnalyzerSettings();
    virtual ~DShotAnalyzerSettings();

    virtual bool SetSettingsFromInterfaces();
    void UpdateInterfacesFromSettings();
    virtual void LoadSettings( const char* settings );
    virtual const char* SaveSettings();

    Channel mInputChannel;
    U32 mBitRate;        // kbit/s: 150, 300, 600 or 1200
    bool mBidirectional; // inverted signal + GCR telemetry answer on the same wire
    bool mDecodeEdt;     // interpret Extended DShot Telemetry frames
    U32 mMotorPoles;     // used to convert eRPM to mechanical RPM

  protected:
    AnalyzerSettingInterfaceChannel mInputChannelInterface;
    AnalyzerSettingInterfaceNumberList mBitRateInterface;
    AnalyzerSettingInterfaceNumberList mModeInterface;
    AnalyzerSettingInterfaceBool mDecodeEdtInterface;
    AnalyzerSettingInterfaceInteger mMotorPolesInterface;
};

#endif // DSHOT_ANALYZER_SETTINGS_H

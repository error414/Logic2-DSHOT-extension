#ifndef DSHOT_ANALYZER_H
#define DSHOT_ANALYZER_H

#include <Analyzer.h>
#include <memory>

#include "DShotAnalyzerResults.h"
#include "DShotAnalyzerSettings.h"
#include "DShotSimulationDataGenerator.h"

class ANALYZER_EXPORT DShotAnalyzer : public Analyzer2
{
  public:
    DShotAnalyzer();
    virtual ~DShotAnalyzer();

    virtual void SetupResults();
    virtual void WorkerThread();

    virtual U32 GenerateSimulationData( U64 newest_sample_requested, U32 sample_rate, SimulationChannelDescriptor** simulation_channels );
    virtual U32 GetMinimumSampleRateHz();

    virtual const char* GetAnalyzerName() const;
    virtual bool NeedsRerun();

  protected:
    // Returns false when the signal did not look like a command frame (only markers are added then).
    bool DecodeCommandFrame( U64 start_sample );
    void DecodeTelemetryFrame( U64 start_sample );
    static U32 ToSamples( double samples );

    DShotAnalyzerSettings mSettings;
    std::unique_ptr<DShotAnalyzerResults> mResults;
    AnalyzerChannelData* mSerial;

    DShotSimulationDataGenerator mSimulationDataGenerator;
    bool mSimulationInitialized;

    // Valid while the worker thread runs
    U32 mSampleRateHz;
    double mSamplesPerBit;          // command frame
    double mSamplesPerTelemetryBit; // answer of the ESC
    U64 mIdleSince;                 // sample at which the line last returned to its idle level
};

extern "C" ANALYZER_EXPORT const char* __cdecl GetAnalyzerName();
extern "C" ANALYZER_EXPORT Analyzer* __cdecl CreateAnalyzer();
extern "C" ANALYZER_EXPORT void __cdecl DestroyAnalyzer( Analyzer* analyzer );

#endif // DSHOT_ANALYZER_H

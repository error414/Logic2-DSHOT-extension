#ifndef DSHOT_SIMULATION_DATA_GENERATOR_H
#define DSHOT_SIMULATION_DATA_GENERATOR_H

#include <SimulationChannelDescriptor.h>

class DShotAnalyzerSettings;

class DShotSimulationDataGenerator
{
  public:
    DShotSimulationDataGenerator();
    ~DShotSimulationDataGenerator();

    void Initialize( U32 simulation_sample_rate, DShotAnalyzerSettings* settings );
    U32 GenerateSimulationData( U64 newest_sample_requested, U32 sample_rate, SimulationChannelDescriptor** simulation_channel );

  protected:
    void CreateFrame();
    void CreateTelemetry( U16 data12 );
    void AdvanceBits( double bits );

    DShotAnalyzerSettings* mSettings;
    U32 mSimulationSampleRateHz;
    SimulationChannelDescriptor mSimulationData;

    double mSamplesPerBit;
    double mSampleRemainder; // fractional samples carried over so that timing errors do not accumulate
    U32 mFrameCounter;
};

#endif // DSHOT_SIMULATION_DATA_GENERATOR_H

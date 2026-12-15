#ifndef DSHOT_ANALYZER_RESULTS_H
#define DSHOT_ANALYZER_RESULTS_H

#include <AnalyzerResults.h>
#include <string>

class DShotAnalyzer;
class DShotAnalyzerSettings;

class DShotAnalyzerResults : public AnalyzerResults
{
  public:
    DShotAnalyzerResults( DShotAnalyzer* analyzer, DShotAnalyzerSettings* settings );
    virtual ~DShotAnalyzerResults();

    virtual void GenerateBubbleText( U64 frame_index, Channel& channel, DisplayBase display_base );
    virtual void GenerateExportFile( const char* file, DisplayBase display_base, U32 export_type_user_id );

    virtual void GenerateFrameTabularText( U64 frame_index, DisplayBase display_base );
    virtual void GeneratePacketTabularText( U64 packet_id, DisplayBase display_base );
    virtual void GenerateTransactionTabularText( U64 transaction_id, DisplayBase display_base );

  protected:
    enum Detail
    {
        DETAIL_SHORT,
        DETAIL_MEDIUM,
        DETAIL_FULL
    };

    std::string Describe( const Frame& frame, Detail detail ) const;

    DShotAnalyzerSettings* mSettings;
    DShotAnalyzer* mAnalyzer;
};

#endif // DSHOT_ANALYZER_RESULTS_H

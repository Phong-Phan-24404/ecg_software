#pragma once

#include "ecg_types.h"

#include <QVector>

#include <memory>

class FilterStrategy;
class IHeartbeatClassifier;

class EcgProcessor
{
public:
    explicit EcgProcessor(int sampleRate = 329);
    ~EcgProcessor();

    void reset(int sampleRate);
    void setSelectedFilter(FilterPreset preset);
    void setAiClassifier(std::shared_ptr<IHeartbeatClassifier> classifier);
    void setAiEnabled(bool enabled);
    void setAiConfidenceThreshold(double threshold);
    ProcessFrame processChunk(const QVector<double> &chunk, const QVector<double> &keys);

private:
    static QVector<double> square(const QVector<double> &signal);
    static double standardDeviation(const QVector<double> &signal);
    static void trimToWindow(QVector<double> &signal, int maxSize, int *globalOffset = nullptr);

    QVector<double> movingAverageTail(const QVector<double> &signal, int tailSize) const;
    int findPeak(const QVector<double> &signal, int offset) const;
    int updateRPeaks(const QVector<double> &signal, ProcessFrame &frame);
    void updateAverageWaveform(int peakLocation, ProcessFrame &frame);
    void updateMorphology(ProcessFrame &frame) const;
    int computeArtifactScore();

    int sampleRate_ = 329;
    int peaksOffset_ = 0;
    int averageOffset_ = 0;
    int lastPeakEvaluationKey_ = 0;
    int lastDetectedPeakKey_ = 0;
    int artifactCounterKey_ = 0;
    int bpm_ = 0;
    int lastBpm_ = 0;

    QVector<double> filterHistory_;
    QVector<double> peaksHistory_;
    QVector<double> movingHistory_;
    QVector<double> motionHistory_;
    QVector<double> averageHistory_;
    QVector<double> averagedTemplate_;
    int averagedTemplateCount_ = 0;
    QVector<int> averagePeakLocations_;
    QVector<int> rPeakLocations_;

    std::unique_ptr<FilterStrategy> primaryFilter_;
    std::unique_ptr<FilterStrategy> templateFilter_;
    std::unique_ptr<FilterStrategy> selectedFilter_;
    std::shared_ptr<IHeartbeatClassifier> aiClassifier_;
    bool aiEnabled_ = false;
    double aiConfidenceThreshold_ = 0.70;
    int aiBeatCounter_ = 0;
};

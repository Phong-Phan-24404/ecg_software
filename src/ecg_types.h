#pragma once

#include <QString>
#include <QVector>

#include <array>
#include <algorithm>

enum class FilterPreset
{
    None,
    Bandpass1_35,
    Bandpass0_7_40,
    Bandpass5_25,
    Bandpass10_20,
    Bandpass10_20Ff
};

struct PlotMarker
{
    bool valid = false;
    double key = 0.0;
    double value = 0.0;
};

struct AiBeatResult
{
    bool valid = false;
    int beatIndex = 0;
    int classIndex = -1;
    QString label;
    QString displayLabel;
    QString runtime;
    double rPeakKey = 0.0;
    double timeSeconds = 0.0;
    float confidence = 0.0f;
    bool abnormal = false;
    bool lowConfidence = false;
    bool needsReview = false;
    QVector<float> probabilities;
};

struct Metrics
{
    int bpm = 0;
    int qrsMs = 0;
    int qtMs = 0;
    int prMs = 0;
    int artifactPoint = 0;
    bool bpmHigh = false;
    bool qrsHigh = false;
    bool qtHigh = false;
    bool prHigh = false;
    bool peakWarning = false;
};

struct AiSessionStats
{
    // Basic counts
    int totalBeats = 0;
    std::array<int, 5> classCounts{};  // N, S, V, F, Q
    int abnormalCount = 0;
    int lowConfidenceCount = 0;

    // Confidence statistics
    double confidenceSum = 0.0;
    double minConfidence = 1.0;
    double maxConfidence = 0.0;

    // History for detailed review
    QVector<AiBeatResult> beatHistory;

    // Reset for new session
    void reset()
    {
        totalBeats = 0;
        classCounts.fill(0);
        abnormalCount = 0;
        lowConfidenceCount = 0;
        confidenceSum = 0.0;
        minConfidence = 1.0;
        maxConfidence = 0.0;
        beatHistory.clear();
    }

    // Add a beat result to the session
    void addBeatResult(const AiBeatResult &result)
    {
        if (!result.valid)
        {
            return;
        }

        ++totalBeats;

        if (result.classIndex >= 0 && result.classIndex < static_cast<int>(classCounts.size()))
        {
            ++classCounts[static_cast<std::size_t>(result.classIndex)];
        }

        if (result.abnormal)
        {
            ++abnormalCount;
        }

        if (result.lowConfidence)
        {
            ++lowConfidenceCount;
        }

        confidenceSum += result.confidence;
        minConfidence = std::min(minConfidence, static_cast<double>(result.confidence));
        maxConfidence = std::max(maxConfidence, static_cast<double>(result.confidence));

        beatHistory.append(result);
    }

    // Get average confidence
    double getAverageConfidence() const
    {
        return totalBeats > 0 ? confidenceSum / totalBeats : 0.0;
    }

    // Get percentage for a class
    double getClassPercentage(int classIndex) const
    {
        if (totalBeats <= 0 || classIndex < 0 || classIndex >= static_cast<int>(classCounts.size()))
        {
            return 0.0;
        }
        return (100.0 * classCounts[static_cast<std::size_t>(classIndex)]) / totalBeats;
    }

    // Get abnormal percentage
    double getAbnormalPercentage() const
    {
        return totalBeats > 0 ? (100.0 * abnormalCount) / totalBeats : 0.0;
    }
};

struct ProcessFrame
{
    QVector<double> keys;
    QVector<double> raw;
    QVector<double> primaryFiltered;
    QVector<double> selectedFiltered;
    QVector<double> squared;
    QVector<double> movingAverage;
    QVector<double> averageKeys;
    QVector<double> averageSignal;
    QVector<double> artifactKeys;
    QVector<double> artifactValues;
    PlotMarker rPeak;
    PlotMarker qPoint;
    PlotMarker sPoint;
    PlotMarker tPoint;
    PlotMarker pPoint;
    Metrics metrics;
    AiBeatResult ai;
};

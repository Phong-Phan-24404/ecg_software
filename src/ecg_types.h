#pragma once

#include <QString>
#include <QVector>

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

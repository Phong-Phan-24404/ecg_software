#include "ecg_processor.h"

#include "strategies.h"
#include "ai/heartbeat_classifier.h"

#include <QtMath>

#include <algorithm>
#include <utility>

namespace
{
QVector<double> buildLocalKeys(const int size)
{
    QVector<double> keys;
    keys.reserve(size);

    for (int index = 0; index < size; ++index)
    {
        keys.append(index);
    }

    return keys;
}
}  // namespace

EcgProcessor::EcgProcessor(const int sampleRate)
{
    reset(sampleRate);
}

EcgProcessor::~EcgProcessor() = default;

void EcgProcessor::reset(const int sampleRate)
{
    sampleRate_ = sampleRate;
    peaksOffset_ = 0;
    averageOffset_ = 0;
    lastPeakEvaluationKey_ = 0;
    artifactCounterKey_ = 0;
    bpm_ = 0;
    lastBpm_ = 0;

    filterHistory_.clear();
    peaksHistory_.clear();
    movingHistory_.clear();
    motionHistory_.clear();
    averageHistory_.clear();
    averagePeakLocations_.clear();
    rPeakLocations_.clear();
    averagedTemplate_ = QVector<double>(300, 0.0);
    averagedTemplateCount_ = 0;
    lastDetectedPeakKey_ = 0;
    aiBeatCounter_ = 0;

    primaryFilter_ = makeFilterStrategy(FilterPreset::Bandpass10_20);
    templateFilter_ = makeFilterStrategy(FilterPreset::Bandpass1_35);
    selectedFilter_ = makeFilterStrategy(FilterPreset::None);
}

void EcgProcessor::setSelectedFilter(const FilterPreset preset)
{
    selectedFilter_ = makeFilterStrategy(preset);
}

void EcgProcessor::setAiClassifier(std::shared_ptr<IHeartbeatClassifier> classifier)
{
    aiClassifier_ = std::move(classifier);
}

void EcgProcessor::setAiEnabled(const bool enabled)
{
    aiEnabled_ = enabled;
}

void EcgProcessor::setAiConfidenceThreshold(const double threshold)
{
    aiConfidenceThreshold_ = std::clamp(threshold, 0.01, 0.99);
}

ProcessFrame EcgProcessor::processChunk(const QVector<double> &chunk, const QVector<double> &keys)
{
    ProcessFrame frame;
    frame.keys = keys;
    frame.raw = chunk;

    if (chunk.isEmpty() || keys.isEmpty())
    {
        return frame;
    }

    if (artifactCounterKey_ == 0)
    {
        artifactCounterKey_ = static_cast<int>(keys.first());
    }

    filterHistory_ += chunk;
    motionHistory_ += chunk;
    trimToWindow(filterHistory_, 2 * sampleRate_);
    trimToWindow(motionHistory_, std::max(1, static_cast<int>(sampleRate_ / 2.5)));

    frame.primaryFiltered = primaryFilter_->apply(filterHistory_, keys);

    const QVector<double> templateFiltered = templateFilter_->apply(filterHistory_, keys);
    averageHistory_ += templateFiltered;
    trimToWindow(averageHistory_, 4 * sampleRate_, &averageOffset_);

    peaksHistory_ += frame.primaryFiltered;
    trimToWindow(peaksHistory_, 3 * sampleRate_, &peaksOffset_);

    frame.squared = square(frame.primaryFiltered);
    movingHistory_ += frame.squared;
    trimToWindow(movingHistory_, 2 * sampleRate_);
    frame.movingAverage = movingAverageTail(movingHistory_, keys.size());

    if (selectedFilter_ != nullptr)
    {
        frame.selectedFiltered = selectedFilter_->apply(filterHistory_, keys);
    }

    int peakLocation = 0;
    const int currentKey = static_cast<int>(keys.last());

    if ((currentKey - lastPeakEvaluationKey_) >= std::max(1, sampleRate_ / 4))
    {
        peakLocation = updateRPeaks(peaksHistory_, frame);
        lastPeakEvaluationKey_ = currentKey;
    }

    if (peakLocation > 0)
    {
        updateAverageWaveform(peakLocation, frame);
    }

    if (!frame.averageSignal.isEmpty())
    {
        updateMorphology(frame);
    }

    frame.metrics.artifactPoint = computeArtifactScore();
    frame.metrics.bpm = bpm_;
    frame.metrics.bpmHigh = bpm_ > 120;

    for (int key = artifactCounterKey_; key <= currentKey; ++key)
    {
        frame.artifactKeys.append(key);
        frame.artifactValues.append(frame.metrics.artifactPoint);
    }

    artifactCounterKey_ = currentKey + 1;
    return frame;
}

QVector<double> EcgProcessor::square(const QVector<double> &signal)
{
    QVector<double> result;
    result.reserve(signal.size());

    for (const double value : signal)
    {
        result.append(value * value);
    }

    return result;
}

double EcgProcessor::standardDeviation(const QVector<double> &signal)
{
    if (signal.isEmpty())
    {
        return 0.0;
    }

    double sum = 0.0;

    for (const double value : signal)
    {
        sum += value;
    }

    const double mean = sum / static_cast<double>(signal.size());
    double variance = 0.0;

    for (const double value : signal)
    {
        const double delta = value - mean;
        variance += delta * delta;
    }

    return qSqrt(variance / static_cast<double>(signal.size()));
}

void EcgProcessor::trimToWindow(QVector<double> &signal, const int maxSize, int *globalOffset)
{
    if (maxSize <= 0 || signal.size() <= maxSize)
    {
        return;
    }

    const int overflow = signal.size() - maxSize;
    signal.remove(0, overflow);

    if (globalOffset != nullptr)
    {
        *globalOffset += overflow;
    }
}

QVector<double> EcgProcessor::movingAverageTail(const QVector<double> &signal, const int tailSize) const
{
    if (signal.isEmpty() || tailSize <= 0)
    {
        return {};
    }

    const int window = std::max(1, sampleRate_ / 9);
    QVector<double> averaged(signal.size(), 0.0);
    double rollingSum = 0.0;

    for (int index = 0; index < signal.size(); ++index)
    {
        rollingSum += signal[index];

        if (index >= window)
        {
            rollingSum -= signal[index - window];
        }

        const int divisor = std::min(index + 1, window);
        averaged[index] = rollingSum / static_cast<double>(divisor);
    }

    const int start = std::max(0, averaged.size() - tailSize);
    QVector<double> tail;
    tail.reserve(averaged.size() - start);

    for (int index = start; index < averaged.size(); ++index)
    {
        tail.append(averaged[index]);
    }

    return tail;
}

int EcgProcessor::findPeak(const QVector<double> &signal, const int offset) const
{
    if (signal.size() < 3)
    {
        return 0;
    }

    double threshold = 6.0;
    QVector<int> candidates;

    for (int index = 1; index < signal.size() - 1; ++index)
    {
        if (signal[index] >= signal[index + 1] &&
            signal[index - 1] <= signal[index] &&
            signal[index] > threshold)
        {
            candidates.append(index);
        }
    }

    if (candidates.isEmpty())
    {
        return 0;
    }

    QVector<int> filtered = candidates;
    const double windowWidth = 0.5 * sampleRate_;
    int removed = 0;

    for (int index = 0; index < candidates.size() - 1 && (index - removed + 1) < filtered.size(); ++index)
    {
        const int current = index - removed;

        if (filtered[current + 1] - filtered[current] > windowWidth)
        {
            continue;
        }

        if (signal[filtered[current + 1]] >= signal[filtered[current]])
        {
            threshold = signal[filtered[current + 1]];
            filtered.remove(current);
            ++removed;
        }
        else
        {
            threshold = signal[filtered[current]];
            filtered.remove(current + 1);
            ++removed;
        }
    }

    if (filtered.isEmpty())
    {
        return 0;
    }

    return filtered.last() + offset;
}

int EcgProcessor::updateRPeaks(const QVector<double> &signal, ProcessFrame &frame)
{
    const int peakLocation = findPeak(signal, peaksOffset_);

    if (peakLocation <= 0 || (peakLocation - peaksOffset_) < 0)
    {
        frame.metrics.peakWarning = (lastDetectedPeakKey_ > 0) &&
                                    ((static_cast<int>(frame.keys.last()) - lastDetectedPeakKey_) > (2 * sampleRate_));
        return 0;
    }

    if (!rPeakLocations_.isEmpty() &&
        (peakLocation == rPeakLocations_.last() ||
         qAbs(peakLocation - rPeakLocations_.last()) <= (sampleRate_ / 2.5)))
    {
        return 0;
    }

    rPeakLocations_.append(peakLocation);

    if (rPeakLocations_.size() > 5)
    {
        rPeakLocations_.remove(0, rPeakLocations_.size() - 5);
    }

    if (rPeakLocations_.size() > 1)
    {
        const double intervalSeconds =
            static_cast<double>(rPeakLocations_.last() - rPeakLocations_[rPeakLocations_.size() - 2]) /
            static_cast<double>(sampleRate_);

        if (intervalSeconds > 0.0)
        {
            bpm_ = qRound(60.0 / intervalSeconds);
        }
    }

    const int localIndex = peakLocation - peaksOffset_;

    if (localIndex >= 0 && localIndex < signal.size())
    {
        frame.rPeak.valid = true;
        frame.rPeak.key = static_cast<double>(peakLocation);
        frame.rPeak.value = signal[localIndex];
    }

    frame.metrics.peakWarning = false;
    lastDetectedPeakKey_ = peakLocation;
    return peakLocation;
}

void EcgProcessor::updateAverageWaveform(const int peakLocation, ProcessFrame &frame)
{
    averagePeakLocations_.append(peakLocation);

    if (averagePeakLocations_.isEmpty())
    {
        return;
    }

    if (averagePeakLocations_.first() < (averageOffset_ + 150))
    {
        averagePeakLocations_.removeFirst();
        return;
    }

    if (averagePeakLocations_.size() <= 2)
    {
        return;
    }

    const int firstPeak = averagePeakLocations_.first();
    const int start = firstPeak - 150 - averageOffset_;
    const int windowWidth = 300;

    if (start < 0 || (start + windowWidth) > averageHistory_.size())
    {
        return;
    }

    QVector<double> segment(windowWidth, 0.0);

    for (int index = 0; index < windowWidth; ++index)
    {
        segment[index] = averageHistory_[start + index];
        averagedTemplate_[index] = ((averagedTemplate_[index] + segment[index]) / 2.0) + 10.0;
    }

    if (aiEnabled_ && aiClassifier_ != nullptr && aiClassifier_->isLoaded())
    {
        AiBeatResult aiResult = aiClassifier_->classifyBeat(segment, sampleRate_);

        if (aiResult.valid)
        {
            aiResult.beatIndex = ++aiBeatCounter_;
            aiResult.rPeakKey = static_cast<double>(firstPeak);
            aiResult.timeSeconds = static_cast<double>(firstPeak) / static_cast<double>(std::max(1, sampleRate_));
            aiResult.lowConfidence = aiResult.confidence < static_cast<float>(aiConfidenceThreshold_);
            aiResult.needsReview = aiResult.abnormal || aiResult.lowConfidence;
            frame.ai = aiResult;
        }
    }

    frame.averageKeys = buildLocalKeys(windowWidth);
    frame.averageSignal = averagedTemplate_;

    ++averagedTemplateCount_;
    if (averagedTemplateCount_ >= 4)
    {
        averagedTemplateCount_ = 0;
        averagedTemplate_ = QVector<double>(windowWidth, 0.0);
    }

    const int trimTarget = std::max(0, firstPeak - 20 - averageOffset_);

    if (trimTarget > 0)
    {
        const int removeCount = std::min(trimTarget, averageHistory_.size());
        averageHistory_.remove(0, removeCount);
        averageOffset_ += removeCount;
    }

    averagePeakLocations_.removeFirst();
}

void EcgProcessor::updateMorphology(ProcessFrame &frame) const
{
    const QVector<double> &signal = frame.averageSignal;

    if (signal.size() < 50)
    {
        return;
    }

    const int peakLocation = findPeak(signal, 0);

    if (peakLocation <= 0 || peakLocation >= signal.size())
    {
        return;
    }

    const int qWindow = std::max(1, sampleRate_ / 10);
    const int sWindow = std::max(1, sampleRate_ / 9);

    int qLocation = -1;
    int sLocation = -1;

    for (int index = std::max(1, peakLocation - qWindow); index < peakLocation; ++index)
    {
        if (signal[index - 1] >= signal[index] && signal[index] <= signal[index + 1] &&
            (qLocation < 0 || signal[index] <= signal[qLocation]))
        {
            qLocation = index;
        }
    }

    for (int index = peakLocation; index < std::min(signal.size() - 1, peakLocation + sWindow); ++index)
    {
        if (signal[index - 1] >= signal[index] && signal[index] <= signal[index + 1] &&
            (sLocation < 0 || signal[index] <= signal[sLocation]))
        {
            sLocation = index;
        }
    }

    if (qLocation >= 0)
    {
        frame.qPoint.valid = true;
        frame.qPoint.key = static_cast<double>(qLocation);
        frame.qPoint.value = signal[qLocation];
    }

    if (sLocation >= 0)
    {
        frame.sPoint.valid = true;
        frame.sPoint.key = static_cast<double>(sLocation);
        frame.sPoint.value = signal[sLocation];
    }

    if (sLocation >= 0)
    {
        QVector<double> tSection;

        for (int index = sLocation; index < signal.size() - std::max(1, sampleRate_ / 10); ++index)
        {
            tSection.append(signal[index]);
        }

        const int tPeak = findPeak(tSection, 0);

        if (tPeak > 0 && (tPeak + sLocation) < signal.size())
        {
            const int location = tPeak + sLocation;
            frame.tPoint.valid = true;
            frame.tPoint.key = static_cast<double>(location);
            frame.tPoint.value = signal[location];
        }
    }

    if (qLocation > 40)
    {
        QVector<double> pSection;

        for (int index = 40; index < qLocation; ++index)
        {
            pSection.append(signal[index]);
        }

        const int pPeak = findPeak(pSection, 0);

        if (pPeak > 0 && (pPeak + 40) < signal.size())
        {
            const int location = pPeak + 40;
            frame.pPoint.valid = true;
            frame.pPoint.key = static_cast<double>(location);
            frame.pPoint.value = signal[location];
        }
    }

    if (qLocation >= 0 && sLocation >= 0)
    {
        frame.metrics.qrsMs = qRound(1000.0 * static_cast<double>(sLocation - qLocation) /
                                     static_cast<double>(sampleRate_));
        frame.metrics.qrsHigh = frame.metrics.qrsMs >= 200;
    }

    if (qLocation >= 0 && frame.tPoint.valid)
    {
        frame.metrics.qtMs = qRound(1000.0 * (frame.tPoint.key - static_cast<double>(qLocation)) /
                                    static_cast<double>(sampleRate_));
        frame.metrics.qtHigh = frame.metrics.qtMs >= 400;
    }

    if (frame.pPoint.valid)
    {
        frame.metrics.prMs = qRound(1000.0 * (static_cast<double>(peakLocation) - frame.pPoint.key) /
                                    static_cast<double>(sampleRate_));
        frame.metrics.prHigh = frame.metrics.prMs >= 200;
    }
}

int EcgProcessor::computeArtifactScore()
{
    int score = 0;

    if (standardDeviation(motionHistory_) >= 31.0)
    {
        score += 3;
    }

    if (bpm_ > 120)
    {
        score += 2;
    }

    if (qAbs(lastBpm_ - bpm_) > 50)
    {
        score += 1;
    }

    if (lastBpm_ != bpm_)
    {
        lastBpm_ = bpm_;
    }

    return std::clamp(score, 0, 5);
}

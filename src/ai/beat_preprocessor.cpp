#include "ai/beat_preprocessor.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
float clamp01(const double value)
{
    if (!std::isfinite(value))
    {
        return 0.0f;
    }

    if (value < 0.0)
    {
        return 0.0f;
    }

    if (value > 1.0)
    {
        return 1.0f;
    }

    return static_cast<float>(value);
}
}

namespace BeatPreprocessor
{
QVector<float> toModelInput187(const QVector<double> &beatWindow)
{
    QVector<float> output(kModelInputSamples, 0.0f);

    if (beatWindow.isEmpty())
    {
        return output;
    }

    double minValue = std::numeric_limits<double>::infinity();
    double maxValue = -std::numeric_limits<double>::infinity();

    for (const double value : beatWindow)
    {
        if (!std::isfinite(value))
        {
            continue;
        }

        minValue = std::min(minValue, value);
        maxValue = std::max(maxValue, value);
    }

    if (!std::isfinite(minValue) || !std::isfinite(maxValue) || std::abs(maxValue - minValue) < 1.0e-9)
    {
        return output;
    }

    // The Kaggle MIT-BIH heartbeat CSV used for training stores one normalized beat
    // as 187 samples followed by the label. We therefore resample each detected beat
    // to 187 points and normalize it to [0, 1] before inference.
    if (beatWindow.size() == 1)
    {
        output[0] = clamp01((beatWindow[0] - minValue) / (maxValue - minValue));
        return output;
    }

    for (int targetIndex = 0; targetIndex < kModelInputSamples; ++targetIndex)
    {
        const double sourcePosition = static_cast<double>(targetIndex) *
                                      static_cast<double>(beatWindow.size() - 1) /
                                      static_cast<double>(kModelInputSamples - 1);
        const int left = static_cast<int>(std::floor(sourcePosition));
        const int right = std::min(left + 1, beatWindow.size() - 1);
        const double alpha = sourcePosition - static_cast<double>(left);
        const double interpolated = (1.0 - alpha) * beatWindow[left] + alpha * beatWindow[right];
        output[targetIndex] = clamp01((interpolated - minValue) / (maxValue - minValue));
    }

    return output;
}
}

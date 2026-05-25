#pragma once

#include <QVector>

namespace BeatPreprocessor
{
constexpr int kModelInputSamples = 187;

QVector<float> toModelInput187(const QVector<double> &beatWindow);
}

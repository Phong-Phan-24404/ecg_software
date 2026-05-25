#pragma once

#include "ecg_types.h"

#include <QString>
#include <QVector>

#include <memory>

class IHeartbeatClassifier
{
public:
    virtual ~IHeartbeatClassifier() = default;

    virtual bool load(const QString &modelPath, QString *errorMessage = nullptr) = 0;
    virtual bool isLoaded() const = 0;
    virtual QString runtimeName() const = 0;
    virtual QString statusText() const = 0;
    virtual AiBeatResult classifyBeat(const QVector<double> &beatWindow, int sampleRate) = 0;
};

std::shared_ptr<IHeartbeatClassifier> createDefaultHeartbeatClassifier();

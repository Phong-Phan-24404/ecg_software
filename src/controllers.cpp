#include "controllers.h"

#include "ai/heartbeat_classifier.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QCoreApplication>
#include <QFile>
#include <QFileDialog>
#include <QSerialPortInfo>
#include <QTextStream>
#include <QtMath>

#include <algorithm>

namespace
{
QString resolveDefaultAiModelPath()
{
    const QString envPath = qEnvironmentVariable("ECG_XMODEL_PATH").trimmed();
    if (!envPath.isEmpty())
    {
        return envPath;
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        appDir + "/models/ecg_1dcnn_2d_dpu.xmodel",
        appDir + "/../models/ecg_1dcnn_2d_dpu.xmodel",
        QDir::currentPath() + "/models/ecg_1dcnn_2d_dpu.xmodel",
        QDir::currentPath() + "/../models/ecg_1dcnn_2d_dpu.xmodel"};

    for (const QString &candidate : candidates)
    {
        if (QFileInfo::exists(candidate))
        {
            return QFileInfo(candidate).absoluteFilePath();
        }
    }

    return candidates.first();
}
}

RealtimeController::RealtimeController(QObject *parent)
    : QObject(parent), view_(new RealtimeWindow()), processor_(329)
{
    connect(view_, &RealtimeWindow::saveDirectoryRequested, this, &RealtimeController::pickSaveDirectory);
    connect(&timer_, &QTimer::timeout, this, &RealtimeController::poll);
    timer_.setInterval(20);
}

void RealtimeController::show()
{
    view_->show();

    if (source_ != nullptr)
    {
        return;
    }

    const QString portName = resolveSerialPort();

    if (portName.isEmpty())
    {
        view_->setStatusMessage("No Linux serial device found. Set ECG_SERIAL_PORT or connect /dev/ttyUSB0.");
        return;
    }

    source_ = std::make_unique<SerialSignalSource>(portName);
    QString errorMessage;

    if (!source_->open(&errorMessage))
    {
        view_->setStatusMessage(errorMessage);
        return;
    }

    view_->setStatusMessage(QString("Streaming from %1").arg(portName));
    timer_.start();
}

void RealtimeController::pickSaveDirectory()
{
    saveDirectory_ = QFileDialog::getExistingDirectory(
        view_,
        "Choose save directory",
        QDir::homePath());
}

void RealtimeController::poll()
{
    if (source_ == nullptr)
    {
        return;
    }

    const QVector<double> chunk = source_->readChunk();

    if (chunk.isEmpty())
    {
        return;
    }

    QVector<double> keys;
    keys.reserve(chunk.size());

    for (int index = 0; index < chunk.size(); ++index)
    {
        keys.append(nextKey_++);
    }

    const ProcessFrame frame = processor_.processChunk(chunk, keys);
    view_->renderFrame(frame);
    view_->setStatusMessage(QString("Samples: %1").arg(nextKey_));

    if (saveDirectory_.isEmpty())
    {
        return;
    }

    if (view_->saveRawEnabled())
    {
        appendRawData(chunk);
    }

    if (view_->saveQrsEnabled() && frame.metrics.qrsMs > 0 && frame.metrics.qrsMs != lastSavedQrs_)
    {
        appendMetric("QRS.csv", frame.metrics.qrsMs);
        lastSavedQrs_ = frame.metrics.qrsMs;
    }

    if (view_->saveQtEnabled() && frame.metrics.qtMs > 0 && frame.metrics.qtMs != lastSavedQt_)
    {
        appendMetric("QT.csv", frame.metrics.qtMs);
        lastSavedQt_ = frame.metrics.qtMs;
    }

    if (view_->savePrEnabled() && frame.metrics.prMs > 0 && frame.metrics.prMs != lastSavedPr_)
    {
        appendMetric("PR.csv", frame.metrics.prMs);
        lastSavedPr_ = frame.metrics.prMs;
    }
}

void RealtimeController::appendRawData(const QVector<double> &samples) const
{
    QFile file(saveDirectory_ + "/Raw_data.csv");

    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
    {
        return;
    }

    QTextStream stream(&file);

    for (const double value : samples)
    {
        stream << value << '\n';
    }
}

void RealtimeController::appendMetric(const QString &fileName, const int value) const
{
    QFile file(saveDirectory_ + "/" + fileName);

    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
    {
        return;
    }

    QTextStream stream(&file);
    stream << value << '\n';
}

QString RealtimeController::resolveSerialPort() const
{
    const QString envPort = qEnvironmentVariable("ECG_SERIAL_PORT").trimmed();

    if (!envPort.isEmpty())
    {
        return envPort;
    }

    const auto ports = QSerialPortInfo::availablePorts();

    const auto preferred = std::find_if(
        ports.begin(),
        ports.end(),
        [](const QSerialPortInfo &info)
        {
            const QString portName = info.portName();
            return portName.startsWith("ttyUSB") || portName.startsWith("ttyACM") ||
                   portName.startsWith("ttyS");
        });

    if (preferred != ports.end())
    {
        return preferred->systemLocation();
    }

    if (!ports.isEmpty())
    {
        return ports.first().systemLocation();
    }

    return {};
}

FileController::FileController(QObject *parent)
    : QObject(parent), view_(new FileWindow()), processor_(329), aiClassifier_(createDefaultHeartbeatClassifier())
{
    aiModelPath_ = resolveDefaultAiModelPath();
    view_->setAiModelPath(aiModelPath_);

    QString aiMessage;
    const bool loaded = aiClassifier_->load(aiModelPath_, &aiMessage);
    view_->setAiStatus(loaded ? aiClassifier_->statusText() : aiMessage, aiClassifier_->runtimeName(), loaded);

    connect(view_, &FileWindow::browseRequested, this, &FileController::browseCsv);
    connect(view_, &FileWindow::browseAiModelRequested, this, &FileController::browseAiModel);
    connect(view_, &FileWindow::readRequested, this, &FileController::start);
    connect(&timer_, &QTimer::timeout, this, &FileController::playNextChunk);
}

void FileController::show()
{
    view_->show();
}

void FileController::browseCsv()
{
    const QString path = QFileDialog::getOpenFileName(
        view_,
        "Open ECG CSV",
        QDir::homePath(),
        "CSV files (*.csv);;All files (*)");

    if (!path.isEmpty())
    {
        view_->setCsvPath(path);
    }
}

void FileController::browseAiModel()
{
    const QString path = QFileDialog::getOpenFileName(
        view_,
        "Open Vitis AI xmodel",
        QFileInfo(aiModelPath_).absolutePath().isEmpty() ? QDir::homePath() : QFileInfo(aiModelPath_).absolutePath(),
        "Vitis AI xmodel (*.xmodel);;All files (*)");

    if (path.isEmpty())
    {
        return;
    }

    aiModelPath_ = path;
    view_->setAiModelPath(path);

    QString aiMessage;
    const bool loaded = aiClassifier_->load(aiModelPath_, &aiMessage);
    view_->setAiStatus(loaded ? aiClassifier_->statusText() : aiMessage, aiClassifier_->runtimeName(), loaded);
}

void FileController::start()
{
    const int sampleRate = view_->sampleRate();

    if (sampleRate <= 0)
    {
        view_->showError("Enter a valid sampling rate.");
        return;
    }

    if (view_->csvPath().isEmpty())
    {
        view_->showError("Choose a CSV file first.");
        return;
    }

    timer_.stop();
    source_ = std::make_unique<CsvSignalSource>(view_->csvPath());
    QString errorMessage;

    if (!source_->open(&errorMessage))
    {
        view_->showError(errorMessage);
        return;
    }

    QString aiMessage;
    const bool aiLoaded = aiClassifier_->load(view_->aiModelPath(), &aiMessage);
    view_->setAiStatus(aiLoaded ? aiClassifier_->statusText() : aiMessage, aiClassifier_->runtimeName(), aiLoaded);

    processor_.reset(sampleRate);
    processor_.setSelectedFilter(view_->selectedFilter());
    processor_.setAiClassifier(aiClassifier_);
    processor_.setAiEnabled(view_->aiEnabled() && aiLoaded);
    processor_.setAiConfidenceThreshold(view_->aiConfidenceThreshold());
    nextKey_ = 0;
    view_->resetPlots();

    // Initialize AI session tracking
    aiSessionStats_.reset();
    aiEnabledThisSession_ = view_->aiEnabled() && aiLoaded;

    timer_.setInterval(std::max(1, qRound((1000.0 * source_->chunkSize()) / sampleRate)));
    timer_.start();
}

void FileController::playNextChunk()
{
    if (source_ == nullptr)
    {
        return;
    }

    processor_.setSelectedFilter(view_->selectedFilter());
    processor_.setAiEnabled(view_->aiEnabled() && aiClassifier_ != nullptr && aiClassifier_->isLoaded());
    processor_.setAiConfidenceThreshold(view_->aiConfidenceThreshold());
    const QVector<double> chunk = source_->readChunk();

    if (chunk.isEmpty())
    {
        timer_.stop();
        showAiSummary();
        return;
    }

    QVector<double> keys;
    keys.reserve(chunk.size());

    for (int index = 0; index < chunk.size(); ++index)
    {
        keys.append(nextKey_++);
    }

    const ProcessFrame frame = processor_.processChunk(chunk, keys);
    view_->renderFrame(frame);

    // Track AI results if enabled
    if (aiEnabledThisSession_ && frame.ai.valid)
    {
        aiSessionStats_.addBeatResult(frame.ai);
    }

    if (source_->atEnd())
    {
        timer_.stop();
        showAiSummary();
    }
}

void FileController::stopReading()
{
    timer_.stop();
    showAiSummary();
}

void FileController::showAiSummary()
{
    if (!aiEnabledThisSession_)
    {
        return;
    }

    view_->showAiSummary(aiSessionStats_);
}

StartController::StartController(QObject *parent)
    : QObject(parent)
{
    connect(&view_, &StartDialog::realtimeRequested, this, &StartController::openRealtime);
    connect(&view_, &StartDialog::fileRequested, this, &StartController::openFile);
}

void StartController::show()
{
    view_.show();
}

void StartController::openRealtime()
{
    auto *controller = new RealtimeController(this);
    controller->show();
    view_.close();
}

void StartController::openFile()
{
    auto *controller = new FileController(this);
    controller->show();
    view_.close();
}

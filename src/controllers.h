#pragma once

#include "ecg_processor.h"
#include "sources.h"
#include "views.h"

#include <QTimer>

#include <memory>

class RealtimeController final : public QObject
{
    Q_OBJECT

public:
    explicit RealtimeController(QObject *parent = nullptr);
    void show();

private slots:
    void pickSaveDirectory();
    void poll();

private:
    void appendRawData(const QVector<double> &samples) const;
    void appendMetric(const QString &fileName, int value) const;
    QString resolveSerialPort() const;

    RealtimeWindow *view_;
    std::unique_ptr<SerialSignalSource> source_;
    EcgProcessor processor_;
    QTimer timer_;
    int nextKey_ = 0;
    int lastSavedQrs_ = -1;
    int lastSavedQt_ = -1;
    int lastSavedPr_ = -1;
    QString saveDirectory_;
};

class IHeartbeatClassifier;

class FileController final : public QObject
{
    Q_OBJECT

public:
    explicit FileController(QObject *parent = nullptr);
    void show();

private slots:
    void browseCsv();
    void browseAiModel();
    void start();
    void playNextChunk();
    void stopReading();

private:
    void showAiSummary();

    FileWindow *view_;
    std::unique_ptr<CsvSignalSource> source_;
    EcgProcessor processor_;
    QTimer timer_;
    std::shared_ptr<IHeartbeatClassifier> aiClassifier_;
    QString aiModelPath_;
    int nextKey_ = 0;
    
    // AI session tracking
    AiSessionStats aiSessionStats_;
    bool aiEnabledThisSession_ = false;
};

class StartController final : public QObject
{
    Q_OBJECT

public:
    explicit StartController(QObject *parent = nullptr);
    void show();

private slots:
    void openRealtime();
    void openFile();

private:
    StartDialog view_;
};

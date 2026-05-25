#pragma once

#include "ecg_types.h"
#include "qcustomplot.h"

#include <QDialog>
#include <QMainWindow>
#include <QString>

#include <array>

class QLCDNumber;
class QCheckBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

QT_BEGIN_NAMESPACE
namespace Ui
{
class options_first;
class MainWindow;
class Open_file;
}
QT_END_NAMESPACE

class StartDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit StartDialog(QWidget *parent = nullptr);
    ~StartDialog() override;

signals:
    void realtimeRequested();
    void fileRequested();

private:
    Ui::options_first *ui_;
};

class RealtimeWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit RealtimeWindow(QWidget *parent = nullptr);
    ~RealtimeWindow() override;

    void renderFrame(const ProcessFrame &frame);
    void setStatusMessage(const QString &message);
    bool saveRawEnabled() const;
    bool saveQrsEnabled() const;
    bool saveQtEnabled() const;
    bool savePrEnabled() const;

signals:
    void saveDirectoryRequested();

private:
    void configurePlots();
    void setupPlotTitle(QCustomPlot *plot, const QString &title) const;
    void setupAveragePlot();
    void updateMetricDisplay(QLCDNumber *lcd, int value, bool alert) const;

    Ui::MainWindow *ui_;
};

class FileWindow final : public QDialog
{
    Q_OBJECT

public:
    explicit FileWindow(QWidget *parent = nullptr);
    ~FileWindow() override;

    void renderFrame(const ProcessFrame &frame);
    QString csvPath() const;
    void setCsvPath(const QString &path);
    void resetPlots();
    int sampleRate() const;
    FilterPreset selectedFilter() const;
    bool aiEnabled() const;
    double aiConfidenceThreshold() const;
    QString aiModelPath() const;
    void setAiModelPath(const QString &path);
    void setAiStatus(const QString &status, const QString &runtime, bool loaded);
    void showError(const QString &message);
    void showAiSummary(const AiSessionStats &stats);

signals:
    void browseRequested();
    void readRequested();
    void browseAiModelRequested();

private:
    void configurePlots();
    void setupPlotTitle(QCustomPlot *plot, const QString &title) const;
    void setupAveragePlot();
    void setupAiPanel();
    void renderAiResult(const AiBeatResult &result);
    void resetAiPanel();
    void updateAiCounts();
    void updateMetricDisplay(QLCDNumber *lcd, int value, bool alert) const;

    Ui::Open_file *ui_;
    QString csvPath_;
    QString aiModelPath_;

    QGroupBox *aiGroup_ = nullptr;
    QCheckBox *aiEnableCheck_ = nullptr;
    QLineEdit *aiThresholdEdit_ = nullptr;
    QLabel *aiModelStatusLabel_ = nullptr;
    QLabel *aiRuntimeLabel_ = nullptr;
    QLabel *aiModelPathLabel_ = nullptr;
    QLabel *aiCurrentPredictionLabel_ = nullptr;
    QLabel *aiConfidenceLabel_ = nullptr;
    QLabel *aiReviewLabel_ = nullptr;
    QPushButton *aiBrowseModelButton_ = nullptr;
    QTableWidget *aiTable_ = nullptr;
    std::array<QLabel *, 5> aiCountLabels_{};
    QLabel *aiTotalLabel_ = nullptr;
    std::array<int, 5> aiCounts_{};
    int aiTotal_ = 0;
};

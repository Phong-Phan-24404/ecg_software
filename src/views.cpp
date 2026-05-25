#include "views.h"

#include "ai_summary_dialog.h"
#include "ui_mainwindow.h"
#include "ui_open_file.h"
#include "ui_options_first.h"

#include <QFileInfo>
#include <QVBoxLayout>
#include <QFrame>
#include <QColor>
#include <QAbstractItemView>
#include <QTableWidget>
#include <QLineEdit>
#include <QHeaderView>
#include <QGridLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QLabel>
#include <QLCDNumber>
#include <QMessageBox>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>

#include <algorithm>

namespace
{
void enableScatterGraph(QCustomPlot *plot, const int graphIndex)
{
    plot->graph(graphIndex)->setLineStyle(QCPGraph::lsNone);
    plot->graph(graphIndex)->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssStar, 10));
}

void setupAnalysisAxes(QCustomPlot *plot, const int lowerY, const int upperY)
{
    plot->axisRect()->setupFullAxesBox();
    plot->yAxis->setRange(lowerY, upperY);
    plot->yAxis2->setRange(0, 6);
    plot->xAxis2->setVisible(true);
    plot->yAxis2->setVisible(true);
    plot->yAxis2->setTickLabels(true);
    plot->yAxis2->setLabel("Motion Artifact point");
}

void applyLogo(QLabel *label)
{
    if (label == nullptr)
    {
        return;
    }

    const QPixmap logo(":/resources/img/medit_logo.png");

    if (!logo.isNull())
    {
        label->setPixmap(
            logo.scaled(label->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        return;
    }

    label->setText("MEDIT ECG");
}

void clearPlot(QCustomPlot *plot)
{
    if (plot == nullptr)
    {
        return;
    }

    for (int index = 0; index < plot->graphCount(); ++index)
    {
        plot->graph(index)->data()->clear();
    }

    plot->replot();
}

QString percentText(const float confidence)
{
    return QString("%1%").arg(qRound(confidence * 100.0f));
}

QString classColor(const int classIndex)
{
    switch (classIndex)
    {
    case 0:
        return "#1a7f37";
    case 1:
        return "#005cc5";
    case 2:
        return "#d1242f";
    case 3:
        return "#8250df";
    case 4:
    default:
        return "#6e7781";
    }
}
}  // namespace

StartDialog::StartDialog(QWidget *parent)
    : QDialog(parent), ui_(new Ui::options_first)
{
    ui_->setupUi(this);

    applyLogo(ui_->label_medit);

    connect(ui_->Real_time, &QPushButton::clicked, this, &StartDialog::realtimeRequested);
    connect(ui_->Read_from_file, &QPushButton::clicked, this, &StartDialog::fileRequested);
}

StartDialog::~StartDialog()
{
    delete ui_;
}

RealtimeWindow::RealtimeWindow(QWidget *parent)
    : QMainWindow(parent), ui_(new Ui::MainWindow)
{
    ui_->setupUi(this);

    applyLogo(ui_->label_medit);

    configurePlots();
    connect(ui_->Saving_location, &QPushButton::clicked, this, &RealtimeWindow::saveDirectoryRequested);
}

RealtimeWindow::~RealtimeWindow()
{
    delete ui_;
}

void RealtimeWindow::renderFrame(const ProcessFrame &frame)
{
    if (frame.keys.isEmpty())
    {
        return;
    }

    ui_->customplot->graph(0)->addData(frame.keys, frame.raw, true);
    ui_->customplot_analysis->graph(0)->addData(frame.keys, frame.raw, true);

    if (!frame.primaryFiltered.isEmpty())
    {
        ui_->customplot_2->graph(0)->addData(frame.keys, frame.primaryFiltered, true);
    }

    if (!frame.squared.isEmpty())
    {
        ui_->customplot_square->graph(0)->addData(frame.keys, frame.squared, true);
    }

    if (!frame.movingAverage.isEmpty())
    {
        ui_->customplot_moving->graph(0)->addData(frame.keys, frame.movingAverage, true);
    }

    if (frame.rPeak.valid)
    {
        ui_->customplot_2->graph(1)->addData(frame.rPeak.key, frame.rPeak.value);
    }

    if (!frame.averageSignal.isEmpty())
    {
        ui_->customplot_average->graph(0)->setData(frame.averageKeys, frame.averageSignal, true);

        ui_->customplot_average->graph(1)->data()->clear();
        ui_->customplot_average->graph(2)->data()->clear();
        ui_->customplot_average->graph(3)->data()->clear();
        ui_->customplot_average->graph(4)->data()->clear();

        if (frame.qPoint.valid)
        {
            ui_->customplot_average->graph(1)->addData(frame.qPoint.key, frame.qPoint.value);
        }

        if (frame.sPoint.valid)
        {
            ui_->customplot_average->graph(2)->addData(frame.sPoint.key, frame.sPoint.value);
        }

        if (frame.tPoint.valid)
        {
            ui_->customplot_average->graph(3)->addData(frame.tPoint.key, frame.tPoint.value);
        }

        if (frame.pPoint.valid)
        {
            ui_->customplot_average->graph(4)->addData(frame.pPoint.key, frame.pPoint.value);
        }
    }

    if (!frame.artifactKeys.isEmpty())
    {
        ui_->customplot_analysis->graph(1)->addData(frame.artifactKeys, frame.artifactValues, true);
    }

    updateMetricDisplay(ui_->bpm, frame.metrics.bpm, frame.metrics.bpmHigh);
    updateMetricDisplay(ui_->lcdNumber_QRS, frame.metrics.qrsMs, frame.metrics.qrsHigh);
    updateMetricDisplay(ui_->lcdNumber_QT, frame.metrics.qtMs, frame.metrics.qtHigh);
    updateMetricDisplay(ui_->lcdNumber_PR, frame.metrics.prMs, frame.metrics.prHigh);
    ui_->lcdNumber_Artifact->display(frame.metrics.artifactPoint);

    const QStringList artifactColors = {"black", "blue", "green", "purple", "orange", "red"};
    ui_->label_color->setText(
        QString("<font color='%1'>Motion Artifact Point</font>")
            .arg(artifactColors.value(frame.metrics.artifactPoint, "red")));

    if (frame.metrics.peakWarning)
    {
        ui_->label_peak_not_found->setText("<font color='red'>No peaks found recently</font>");
    }
    else
    {
        ui_->label_peak_not_found->clear();
    }

    ui_->customplot->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_2->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_analysis->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_square->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_moving->graph(0)->rescaleValueAxis(false, true);

    ui_->customplot->xAxis->setRange(frame.keys.last(), 1200, Qt::AlignRight);
    ui_->customplot_2->xAxis->setRange(frame.keys.last(), 1200, Qt::AlignRight);
    ui_->customplot_analysis->xAxis->setRange(frame.keys.last(), 1500, Qt::AlignRight);
    ui_->customplot_analysis->xAxis2->setRange(frame.keys.last(), 1500, Qt::AlignRight);
    ui_->customplot_square->xAxis->setRange(frame.keys.last(), 1200, Qt::AlignRight);
    ui_->customplot_moving->xAxis->setRange(frame.keys.last(), 1200, Qt::AlignRight);
    ui_->customplot_average->xAxis->setRange(0, 300);

    ui_->customplot->replot();
    ui_->customplot_2->replot();
    ui_->customplot_average->replot();
    ui_->customplot_analysis->replot();
    ui_->customplot_square->replot();
    ui_->customplot_moving->replot();
}

void RealtimeWindow::setStatusMessage(const QString &message)
{
    ui_->statusBar->showMessage(message);
}

bool RealtimeWindow::saveRawEnabled() const
{
    return ui_->checkBox_raw->isChecked();
}

bool RealtimeWindow::saveQrsEnabled() const
{
    return ui_->checkBox_QRS->isChecked();
}

bool RealtimeWindow::saveQtEnabled() const
{
    return ui_->checkBox_QT->isChecked();
}

bool RealtimeWindow::savePrEnabled() const
{
    return ui_->checkBox_PR->isChecked();
}

void RealtimeWindow::configurePlots()
{
    setupPlotTitle(ui_->customplot, "Raw Data");

    ui_->customplot->addGraph();

    setupPlotTitle(ui_->customplot_2, "Butterworth Band pass filter [10 20]");
    ui_->customplot_2->addGraph();
    ui_->customplot_2->addGraph();
    enableScatterGraph(ui_->customplot_2, 1);

    setupAveragePlot();

    setupPlotTitle(ui_->customplot_analysis, "Analysis window");
    ui_->customplot_analysis->addGraph();
    ui_->customplot_analysis->addGraph(ui_->customplot_analysis->xAxis2, ui_->customplot_analysis->yAxis2);
    setupAnalysisAxes(ui_->customplot_analysis, -100, 100);

    setupPlotTitle(ui_->customplot_square, "Squaring signal");
    ui_->customplot_square->addGraph();

    setupPlotTitle(ui_->customplot_moving, "Moving average");
    ui_->customplot_moving->addGraph();

    ui_->customplot_average->xAxis->setRange(0, 300);
}

void RealtimeWindow::setupPlotTitle(QCustomPlot *plot, const QString &title) const
{
    auto *label = new QCPItemText(plot);
    label->setPositionAlignment(Qt::AlignTop | Qt::AlignHCenter);
    label->position->setType(QCPItemPosition::ptAxisRectRatio);
    label->position->setCoords(0.5, 0.0);
    label->setText(title);
    plot->axisRect()->setupFullAxesBox();
}

void RealtimeWindow::setupAveragePlot()
{
    setupPlotTitle(ui_->customplot_average, "Average Shape");
    ui_->customplot_average->legend->setVisible(true);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(0)->setName("ECG");

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(1)->setName("Q point");
    enableScatterGraph(ui_->customplot_average, 1);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(2)->setName("S point");
    enableScatterGraph(ui_->customplot_average, 2);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(3)->setName("T wave peak");
    enableScatterGraph(ui_->customplot_average, 3);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(4)->setName("P wave peak");
    enableScatterGraph(ui_->customplot_average, 4);
}

void RealtimeWindow::updateMetricDisplay(QLCDNumber *lcd, const int value, const bool alert) const
{
    lcd->display(value);
    QPalette palette = lcd->palette();
    palette.setColor(QPalette::WindowText, alert ? Qt::red : Qt::black);
    lcd->setPalette(palette);
}

FileWindow::FileWindow(QWidget *parent)
    : QDialog(parent), ui_(new Ui::Open_file)
{
    ui_->setupUi(this);

    ui_->listWidget_filter->addItem("Bandpass 1 - 35 Butterworth");
    ui_->listWidget_filter->addItem("Bandpass 0.7 - 40 Butterworth");
    ui_->listWidget_filter->addItem("Bandpass 5 - 25 Butterworth");
    ui_->listWidget_filter->addItem("Bandpass 10 - 20 Forward/Backward");
    ui_->sample_rate->setText("329");
    ui_->sample_rate->setToolTip("Example Raw_data.csv uses sampling rate 329 Hz.");
    ui_->listWidget_filter->clearSelection();
    ui_->listWidget_filter->setCurrentRow(-1);

    configurePlots();
    setupAiPanel();

    connect(ui_->Browse, &QPushButton::clicked, this, &FileWindow::browseRequested);
    connect(ui_->Read, &QPushButton::clicked, this, &FileWindow::readRequested);
    connect(aiBrowseModelButton_, &QPushButton::clicked, this, &FileWindow::browseAiModelRequested);
}

FileWindow::~FileWindow()
{
    delete ui_;
}

void FileWindow::renderFrame(const ProcessFrame &frame)
{
    if (frame.keys.isEmpty())
    {
        return;
    }

    ui_->customplot_raw->graph(0)->addData(frame.keys, frame.raw, true);
    ui_->customplot_analysis->graph(0)->addData(frame.keys, frame.raw, true);

    if (!frame.primaryFiltered.isEmpty())
    {
        ui_->customplot_2->graph(0)->addData(frame.keys, frame.primaryFiltered, true);
    }

    if (!frame.selectedFiltered.isEmpty())
    {
        ui_->customplot_changing->graph(0)->addData(frame.keys, frame.selectedFiltered, true);
    }

    if (frame.rPeak.valid)
    {
        ui_->customplot_2->graph(1)->addData(frame.rPeak.key, frame.rPeak.value);
    }

    if (!frame.averageSignal.isEmpty())
    {
        ui_->customplot_average->graph(0)->setData(frame.averageKeys, frame.averageSignal, true);

        ui_->customplot_average->graph(1)->data()->clear();
        ui_->customplot_average->graph(2)->data()->clear();
        ui_->customplot_average->graph(3)->data()->clear();
        ui_->customplot_average->graph(4)->data()->clear();

        if (frame.qPoint.valid)
        {
            ui_->customplot_average->graph(1)->addData(frame.qPoint.key, frame.qPoint.value);
        }

        if (frame.sPoint.valid)
        {
            ui_->customplot_average->graph(2)->addData(frame.sPoint.key, frame.sPoint.value);
        }

        if (frame.tPoint.valid)
        {
            ui_->customplot_average->graph(3)->addData(frame.tPoint.key, frame.tPoint.value);
        }

        if (frame.pPoint.valid)
        {
            ui_->customplot_average->graph(4)->addData(frame.pPoint.key, frame.pPoint.value);
        }
    }

    if (!frame.artifactKeys.isEmpty())
    {
        ui_->customplot_analysis->graph(1)->addData(frame.artifactKeys, frame.artifactValues, true);
    }

    updateMetricDisplay(ui_->bpm, frame.metrics.bpm, frame.metrics.bpmHigh);
    updateMetricDisplay(ui_->lcdNumber_QRS, frame.metrics.qrsMs, frame.metrics.qrsHigh);
    updateMetricDisplay(ui_->lcdNumber_QT, frame.metrics.qtMs, frame.metrics.qtHigh);
    updateMetricDisplay(ui_->lcdNumber_PR, frame.metrics.prMs, frame.metrics.prHigh);
    ui_->lcdNumber_Artifact->display(frame.metrics.artifactPoint);

    const QStringList artifactColors = {"black", "blue", "green", "purple", "orange", "red"};
    ui_->label_color->setText(
        QString("<font color='%1'>Motion Artifact Point</font>")
            .arg(artifactColors.value(frame.metrics.artifactPoint, "red")));

    if (frame.metrics.peakWarning)
    {
        ui_->label_peak_not_found->setText("<font color='red'>No peaks found recently</font>");
    }
    else
    {
        ui_->label_peak_not_found->clear();
    }

    if (frame.ai.valid)
    {
        renderAiResult(frame.ai);
    }

    ui_->customplot_raw->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_2->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_analysis->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_changing->graph(0)->rescaleValueAxis(false, true);
    ui_->customplot_average->graph(0)->rescaleValueAxis(false, true);

    ui_->customplot_raw->xAxis->setRange(frame.keys.last(), 2 * std::max(1, sampleRate()), Qt::AlignRight);
    ui_->customplot_2->xAxis->setRange(frame.keys.last(), 2 * std::max(1, sampleRate()), Qt::AlignRight);
    ui_->customplot_analysis->xAxis->setRange(frame.keys.last(), 3 * std::max(1, sampleRate()), Qt::AlignRight);
    ui_->customplot_analysis->xAxis2->setRange(frame.keys.last(), 3 * std::max(1, sampleRate()), Qt::AlignRight);
    ui_->customplot_changing->xAxis->setRange(frame.keys.last(), 2 * std::max(1, sampleRate()), Qt::AlignRight);
    ui_->customplot_average->xAxis->setRange(0, 300);

    ui_->customplot_raw->replot();
    ui_->customplot_2->replot();
    ui_->customplot_average->replot();
    ui_->customplot_analysis->replot();
    ui_->customplot_changing->replot();
}

QString FileWindow::csvPath() const
{
    return csvPath_;
}

void FileWindow::setCsvPath(const QString &path)
{
    csvPath_ = path;
    const QFileInfo info(path);
    ui_->Browse->setText(info.exists() ? info.fileName() : "Browse");
    ui_->Browse->setToolTip(path);
}


void FileWindow::resetPlots()
{
    clearPlot(ui_->customplot_raw);
    clearPlot(ui_->customplot_2);
    clearPlot(ui_->customplot_average);
    clearPlot(ui_->customplot_analysis);
    clearPlot(ui_->customplot_changing);
    ui_->label_peak_not_found->clear();
    ui_->label_color->clear();
    resetAiPanel();
}

int FileWindow::sampleRate() const
{
    return ui_->sample_rate->text().toInt();
}

FilterPreset FileWindow::selectedFilter() const
{
    switch (ui_->listWidget_filter->currentRow())
    {
    case 0:
        return FilterPreset::Bandpass1_35;

    case 1:
        return FilterPreset::Bandpass0_7_40;

    case 2:
        return FilterPreset::Bandpass5_25;

    case 3:
        return FilterPreset::Bandpass10_20Ff;

    case -1:
    default:
        return FilterPreset::None;
    }
}

bool FileWindow::aiEnabled() const
{
    return aiEnableCheck_ != nullptr && aiEnableCheck_->isChecked();
}

double FileWindow::aiConfidenceThreshold() const
{
    if (aiThresholdEdit_ == nullptr)
    {
        return 0.70;
    }

    bool ok = false;
    const double thresholdPercent = aiThresholdEdit_->text().toDouble(&ok);
    return ok ? std::clamp(thresholdPercent / 100.0, 0.01, 0.99) : 0.70;
}

QString FileWindow::aiModelPath() const
{
    return aiModelPath_;
}

void FileWindow::setAiModelPath(const QString &path)
{
    aiModelPath_ = path;

    if (aiModelPathLabel_ != nullptr)
    {
        const QFileInfo info(path);
        aiModelPathLabel_->setText(info.exists() ? info.fileName() : "No model selected");
        aiModelPathLabel_->setToolTip(path);
    }
}

void FileWindow::setAiStatus(const QString &status, const QString &runtime, const bool loaded)
{
    if (aiModelStatusLabel_ != nullptr)
    {
        aiModelStatusLabel_->setText(QString("Model Status: <b><font color='%1'>%2</font></b>")
                                         .arg(QString(loaded ? "#1a7f37" : "#d1242f"), status));
    }

    if (aiRuntimeLabel_ != nullptr)
    {
        aiRuntimeLabel_->setText(QString("Runtime: %1").arg(runtime));
    }
}

void FileWindow::showError(const QString &message)
{
    QMessageBox::critical(this, "ECG error", message);
}

void FileWindow::showAiSummary(const AiSessionStats &stats)
{
    auto *dialog = new AiSummaryDialog(stats, this);
    dialog->exec();
    dialog->deleteLater();
}

void FileWindow::configurePlots()
{
    setupPlotTitle(ui_->customplot_raw, "Raw Data");
    ui_->customplot_raw->addGraph();

    setupPlotTitle(ui_->customplot_2, "Butterworth Band pass filter [10 20]");
    ui_->customplot_2->addGraph();
    ui_->customplot_2->addGraph();
    enableScatterGraph(ui_->customplot_2, 1);

    setupAveragePlot();

    setupPlotTitle(ui_->customplot_analysis, "Analysis window");
    ui_->customplot_analysis->addGraph();
    ui_->customplot_analysis->addGraph(ui_->customplot_analysis->xAxis2, ui_->customplot_analysis->yAxis2);
    setupAnalysisAxes(ui_->customplot_analysis, -100, 100);

    setupPlotTitle(ui_->customplot_changing, "User-selected filtered signal");
    ui_->customplot_changing->addGraph();

    ui_->customplot_average->xAxis->setRange(0, 300);
}

void FileWindow::setupAiPanel()
{
    aiGroup_ = new QGroupBox("AI ECG Classification (1D-CNN on MIT-BIH)", this);
    aiGroup_->setGeometry(720, 570, 636, 380);
    aiGroup_->setStyleSheet("QGroupBox { font-weight: bold; color: #0b3d91; } QLabel { font-weight: normal; color: black; }");

    auto *layout = new QGridLayout(aiGroup_);
    layout->setContentsMargins(10, 18, 10, 8);
    layout->setHorizontalSpacing(8);
    layout->setVerticalSpacing(5);

    aiEnableCheck_ = new QCheckBox("Enable AI Classification", aiGroup_);
    aiEnableCheck_->setChecked(true);
    aiThresholdEdit_ = new QLineEdit("70", aiGroup_);
    aiThresholdEdit_->setMaximumWidth(48);
    aiBrowseModelButton_ = new QPushButton("Model", aiGroup_);
    aiBrowseModelButton_->setToolTip("Choose .xmodel generated by Vitis AI quantizer/compiler");
    aiModelPathLabel_ = new QLabel("No model selected", aiGroup_);
    aiModelPathLabel_->setMinimumWidth(140);
    aiModelPathLabel_->setStyleSheet("color: #57606a;");

    layout->addWidget(aiEnableCheck_, 0, 0, 1, 2);
    layout->addWidget(new QLabel("Confidence Threshold:", aiGroup_), 0, 2);
    layout->addWidget(aiThresholdEdit_, 0, 3);
    layout->addWidget(new QLabel("%", aiGroup_), 0, 4);
    layout->addWidget(aiBrowseModelButton_, 0, 5);
    layout->addWidget(aiModelPathLabel_, 0, 6, 1, 2);

    auto *statusBox = new QFrame(aiGroup_);
    statusBox->setFrameShape(QFrame::StyledPanel);
    auto *statusLayout = new QVBoxLayout(statusBox);
    statusLayout->setContentsMargins(8, 6, 8, 6);
    aiModelStatusLabel_ = new QLabel("Model Status: Not loaded", statusBox);
    aiRuntimeLabel_ = new QLabel("Runtime: -", statusBox);
    auto *modelTypeLabel = new QLabel("Model Type: 1D-CNN", statusBox);
    auto *datasetLabel = new QLabel("Dataset: MIT-BIH heartbeat CSV", statusBox);
    statusLayout->addWidget(aiModelStatusLabel_);
    statusLayout->addWidget(aiRuntimeLabel_);
    statusLayout->addWidget(modelTypeLabel);
    statusLayout->addWidget(datasetLabel);
    layout->addWidget(statusBox, 1, 0, 2, 2);

    auto *predictionBox = new QFrame(aiGroup_);
    predictionBox->setFrameShape(QFrame::StyledPanel);
    auto *predictionLayout = new QVBoxLayout(predictionBox);
    predictionLayout->setContentsMargins(8, 6, 8, 6);
    predictionLayout->addWidget(new QLabel("Current Beat Prediction:", predictionBox));
    aiCurrentPredictionLabel_ = new QLabel("Waiting for beat", predictionBox);
    aiCurrentPredictionLabel_->setStyleSheet("font-size: 16px; font-weight: bold; color: #57606a;");
    aiConfidenceLabel_ = new QLabel("Confidence: -", predictionBox);
    aiReviewLabel_ = new QLabel("Ready", predictionBox);
    aiReviewLabel_->setAlignment(Qt::AlignCenter);
    aiReviewLabel_->setStyleSheet("background: #dafbe1; border: 1px solid #1a7f37; padding: 2px;");
    predictionLayout->addWidget(aiCurrentPredictionLabel_);
    predictionLayout->addWidget(aiConfidenceLabel_);
    predictionLayout->addWidget(aiReviewLabel_);
    layout->addWidget(predictionBox, 1, 2, 2, 3);

    auto *summaryBox = new QFrame(aiGroup_);
    summaryBox->setFrameShape(QFrame::StyledPanel);
    auto *summaryLayout = new QGridLayout(summaryBox);
    summaryLayout->setContentsMargins(8, 6, 8, 6);
    summaryLayout->addWidget(new QLabel("Class Summary", summaryBox), 0, 0, 1, 2);

    const QStringList labelNames = {
        "N (Normal)",
        "S (Supraventricular)",
        "V (Ventricular)",
        "F (Fusion)",
        "Q (Unknown)"};

    for (int index = 0; index < labelNames.size(); ++index)
    {
        auto *nameLabel = new QLabel(labelNames[index], summaryBox);
        auto *countLabel = new QLabel("0", summaryBox);
        countLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (index == 2)
        {
            nameLabel->setStyleSheet("color: #d1242f; font-weight: bold;");
            countLabel->setStyleSheet("color: #d1242f; font-weight: bold;");
        }
        aiCountLabels_[static_cast<std::size_t>(index)] = countLabel;
        summaryLayout->addWidget(nameLabel, index + 1, 0);
        summaryLayout->addWidget(countLabel, index + 1, 1);
    }

    aiTotalLabel_ = new QLabel("0", summaryBox);
    aiTotalLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    summaryLayout->addWidget(new QLabel("Total", summaryBox), 6, 0);
    summaryLayout->addWidget(aiTotalLabel_, 6, 1);
    layout->addWidget(summaryBox, 1, 5, 3, 3);

    aiTable_ = new QTableWidget(0, 4, aiGroup_);
    aiTable_->setHorizontalHeaderLabels({"Time (s)", "Class", "Conf. (%)", "Note"});
    aiTable_->verticalHeader()->setVisible(false);
    aiTable_->horizontalHeader()->setStretchLastSection(true);
    aiTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    aiTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    aiTable_->setAlternatingRowColors(true);
    aiTable_->setMaximumHeight(200);
    layout->addWidget(aiTable_, 3, 0, 2, 5);

    resetAiPanel();
}

void FileWindow::renderAiResult(const AiBeatResult &result)
{
    if (!result.valid)
    {
        return;
    }

    const QString color = classColor(result.classIndex);
    aiCurrentPredictionLabel_->setText(QString("<font color='%1'>%2</font>").arg(color, result.displayLabel));
    aiConfidenceLabel_->setText(QString("Confidence: %1 | Runtime: %2")
                                    .arg(percentText(result.confidence), result.runtime));

    if (result.needsReview)
    {
        aiReviewLabel_->setText(result.lowConfidence ? "Low Confidence" : "Needs Review");
        aiReviewLabel_->setStyleSheet("background: #fff8c5; border: 1px solid #9a6700; padding: 2px;");
    }
    else
    {
        aiReviewLabel_->setText("Reviewed");
        aiReviewLabel_->setStyleSheet("background: #dafbe1; border: 1px solid #1a7f37; padding: 2px;");
    }

    if (result.classIndex >= 0 && result.classIndex < static_cast<int>(aiCounts_.size()))
    {
        ++aiCounts_[static_cast<std::size_t>(result.classIndex)];
    }
    ++aiTotal_;
    updateAiCounts();

    aiTable_->insertRow(0);
    const QString note = result.lowConfidence ? "Low Confidence" : (result.needsReview ? "Needs Review" : "Reviewed");
    const QStringList values = {
        QString::number(result.timeSeconds, 'f', 2),
        result.label,
        QString::number(qRound(result.confidence * 100.0f)),
        note};

    for (int col = 0; col < values.size(); ++col)
    {
        auto *item = new QTableWidgetItem(values[col]);
        if (col == 1)
        {
            item->setForeground(QColor(color));
            item->setTextAlignment(Qt::AlignCenter);
        }
        else if (col == 2)
        {
            item->setTextAlignment(Qt::AlignCenter);
        }
        aiTable_->setItem(0, col, item);
    }

    while (aiTable_->rowCount() > 8)
    {
        aiTable_->removeRow(aiTable_->rowCount() - 1);
    }
}

void FileWindow::resetAiPanel()
{
    aiCounts_.fill(0);
    aiTotal_ = 0;

    if (aiCurrentPredictionLabel_ != nullptr)
    {
        aiCurrentPredictionLabel_->setText("Waiting for beat");
        aiCurrentPredictionLabel_->setStyleSheet("font-size: 16px; font-weight: bold; color: #57606a;");
    }

    if (aiConfidenceLabel_ != nullptr)
    {
        aiConfidenceLabel_->setText("Confidence: -");
    }

    if (aiReviewLabel_ != nullptr)
    {
        aiReviewLabel_->setText("Ready");
        aiReviewLabel_->setStyleSheet("background: #dafbe1; border: 1px solid #1a7f37; padding: 2px;");
    }

    if (aiTable_ != nullptr)
    {
        aiTable_->setRowCount(0);
    }

    updateAiCounts();
}

void FileWindow::updateAiCounts()
{
    for (int index = 0; index < static_cast<int>(aiCounts_.size()); ++index)
    {
        if (aiCountLabels_[static_cast<std::size_t>(index)] != nullptr)
        {
            aiCountLabels_[static_cast<std::size_t>(index)]->setText(QString::number(aiCounts_[static_cast<std::size_t>(index)]));
        }
    }

    if (aiTotalLabel_ != nullptr)
    {
        aiTotalLabel_->setText(QString::number(aiTotal_));
    }
}

void FileWindow::setupPlotTitle(QCustomPlot *plot, const QString &title) const
{
    auto *label = new QCPItemText(plot);
    label->setPositionAlignment(Qt::AlignTop | Qt::AlignHCenter);
    label->position->setType(QCPItemPosition::ptAxisRectRatio);
    label->position->setCoords(0.5, 0.0);
    label->setText(title);
    plot->axisRect()->setupFullAxesBox();
}

void FileWindow::setupAveragePlot()
{
    setupPlotTitle(ui_->customplot_average, "Average Shape");
    ui_->customplot_average->legend->setVisible(true);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(0)->setName("ECG");

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(1)->setName("Q point");
    enableScatterGraph(ui_->customplot_average, 1);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(2)->setName("S point");
    enableScatterGraph(ui_->customplot_average, 2);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(3)->setName("T wave peak");
    enableScatterGraph(ui_->customplot_average, 3);

    ui_->customplot_average->addGraph();
    ui_->customplot_average->graph(4)->setName("P wave peak");
    enableScatterGraph(ui_->customplot_average, 4);
}

void FileWindow::updateMetricDisplay(QLCDNumber *lcd, const int value, const bool alert) const
{
    lcd->display(value);
    QPalette palette = lcd->palette();
    palette.setColor(QPalette::WindowText, alert ? Qt::red : Qt::black);
    lcd->setPalette(palette);
}

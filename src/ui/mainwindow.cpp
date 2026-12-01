#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QGraphicsDropShadowEffect>
#include <QColor>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QPixmap>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

// src/core/ 에 구현된 팀원 함수 선언
cv::Mat detectDocument(const cv::Mat& input);
cv::Mat removeShadowAndBinarize(const cv::Mat& input);

namespace {
    cv::Mat s_originalMat;     // 불러온 원본 OpenCV 이미지
    cv::Mat s_processedMat;    // 보정 완료된 OpenCV 이미지 (저장용)
    QImage s_processedImage;   // 보정 완료된 Qt 이미지 (화면 출력용)
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // 1. 이미지 불러오기 버튼 연결
    connect(ui->loadButton, &QPushButton::clicked, this, &MainWindow::loadImage);

    // 2. 문서 보정 버튼 연결 (문서 검출/원근 보정 -> 그림자 제거/이진화)
    connect(ui->processButton, &QPushButton::clicked, this, [this]() {
        if (s_originalMat.empty()) {
            QMessageBox::warning(this, tr("알림"), tr("먼저 원본 이미지를 불러와 주세요."));
            return;
        }

        ui->statusbar->showMessage(tr("문서 보정 처리 중..."));
        QApplication::processEvents();

        const cv::Mat rectified = detectDocument(s_originalMat);
        const cv::Mat scanned = removeShadowAndBinarize(rectified);

        if (scanned.empty()) {
            QMessageBox::warning(this, tr("보정 실패"), tr("문서 보정 중 오류가 발생했습니다."));
            ui->statusbar->showMessage(tr("문서 보정 실패"));
            return;
        }

        s_processedMat = scanned.clone();
        const QImage outImg(s_processedMat.data, s_processedMat.cols, s_processedMat.rows,
            static_cast<int>(s_processedMat.step), QImage::Format_Grayscale8);
        s_processedImage = outImg.copy();

        updateOriginalImageDisplay();
        ui->statusbar->showMessage(tr("문서 보정이 완료되었습니다."));
    });

    // 3. 결과 저장 버튼 연결
    connect(ui->saveButton, &QPushButton::clicked, this, [this]() {
        if (s_processedMat.empty()) {
            QMessageBox::warning(this, tr("알림"), tr("저장할 보정 이미지가 없습니다. 먼저 '문서 보정'을 실행해 주세요."));
            return;
        }

        const QString savePath = QFileDialog::getSaveFileName(
            this,
            tr("보정 결과 저장"),
            tr("scanned_document.png"),
            tr("PNG 이미지 (*.png);;JPEG 이미지 (*.jpg *.jpeg);;모든 파일 (*)"));

        if (savePath.isEmpty())
            return;

        const QByteArray encodedPath = QFile::encodeName(savePath);
        if (cv::imwrite(encodedPath.constData(), s_processedMat)) {
            ui->statusbar->showMessage(tr("저장 완료: ") + savePath);
            QMessageBox::information(this, tr("저장 완료"), tr("보정된 문서 이미지가 저장되었습니다."));
        } else {
            QMessageBox::warning(this, tr("저장 실패"), tr("파일을 저장할 수 없습니다."));
        }
    });

    // 텍스트 색상 변경
    ui->mainTitle->setStyleSheet("color: white;");
    ui->originalTitleLabel->setStyleSheet("color: white;");
    ui->processedTitleLabel->setStyleSheet("color: white;");

    // 원본 이미지 그림자 효과
    auto* originalShadow = new QGraphicsDropShadowEffect();
    originalShadow->setBlurRadius(20);
    originalShadow->setXOffset(0);
    originalShadow->setYOffset(5);
    originalShadow->setColor(QColor(0, 0, 0, 100));
    ui->originalImageLabel->setGraphicsEffect(originalShadow);

    // 보정 이미지 그림자 효과
    auto* processedShadow = new QGraphicsDropShadowEffect();
    processedShadow->setBlurRadius(20);
    processedShadow->setXOffset(0);
    processedShadow->setYOffset(5);
    processedShadow->setColor(QColor(0, 0, 0, 100));
    ui->ProcessedImageLabel->setGraphicsEffect(processedShadow);

    ui->statusbar->showMessage(tr("준비 완료: '이미지 불러오기' 버튼을 눌러 시작하세요."));
}

void MainWindow::loadImage()
{
    const QString fileName = QFileDialog::getOpenFileName(
        this,
        tr("이미지 선택"),
        QString(),
        tr("이미지 파일 (*.jpg *.jpeg *.png *.bmp *.tif *.tiff);;모든 파일 (*)"));

    if (fileName.isEmpty())
        return;

    const QByteArray encodedPath = QFile::encodeName(fileName);
    const cv::Mat bgrImage = cv::imread(encodedPath.constData(), cv::IMREAD_COLOR);
    if (bgrImage.empty()) {
        QMessageBox::warning(this, tr("이미지 열기 실패"), tr("선택한 이미지를 열 수 없습니다."));
        return;
    }

    s_originalMat = bgrImage.clone();
    s_processedMat.release();
    s_processedImage = QImage();

    cv::Mat rgbImage;
    cv::cvtColor(bgrImage, rgbImage, cv::COLOR_BGR2RGB);
    const QImage image(rgbImage.data, rgbImage.cols, rgbImage.rows,
        static_cast<int>(rgbImage.step), QImage::Format_RGB888);
    originalImage = image.copy();

    // 새 이미지를 불러오면 오른쪽 보정 영역 초기화
    ui->ProcessedImageLabel->clear();
    ui->ProcessedImageLabel->setText(tr("보정 결과가 여기에 표시됩니다"));

    updateOriginalImageDisplay();
    ui->statusbar->showMessage(tr("이미지 로드 완료: ") + fileName);
}

void MainWindow::updateOriginalImageDisplay()
{
    if (!originalImage.isNull()) {
        ui->originalImageLabel->setPixmap(
            QPixmap::fromImage(originalImage).scaled(ui->originalImageLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation));
    }

    if (!s_processedImage.isNull()) {
        ui->ProcessedImageLabel->setPixmap(
            QPixmap::fromImage(s_processedImage).scaled(ui->ProcessedImageLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation));
    }
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    updateOriginalImageDisplay();
}

MainWindow::~MainWindow()
{
    delete ui;
}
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

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    connect(ui->loadButton, &QPushButton::clicked, this, &MainWindow::loadImage);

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

    // QFile::encodeName은 현재 플랫폼에서 사용할 파일 경로 인코딩을 적용합니다.
    const QByteArray encodedPath = QFile::encodeName(fileName);
    const cv::Mat bgrImage = cv::imread(encodedPath.constData(), cv::IMREAD_COLOR);
    if (bgrImage.empty()) {
        QMessageBox::warning(this, tr("이미지 열기 실패"), tr("선택한 이미지를 열 수 없습니다."));
        return;
    }

    cv::Mat rgbImage;
    cv::cvtColor(bgrImage, rgbImage, cv::COLOR_BGR2RGB);
    const QImage image(rgbImage.data, rgbImage.cols, rgbImage.rows,
        static_cast<int>(rgbImage.step), QImage::Format_RGB888);
    originalImage = image.copy(); // OpenCV 버퍼가 해제된 뒤에도 이미지 데이터를 보존합니다.
    updateOriginalImageDisplay();
}

void MainWindow::updateOriginalImageDisplay()
{
    if (originalImage.isNull())
        return;

    ui->originalImageLabel->setPixmap(
        QPixmap::fromImage(originalImage).scaled(ui->originalImageLabel->size(),
            Qt::KeepAspectRatio,
            Qt::SmoothTransformation));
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
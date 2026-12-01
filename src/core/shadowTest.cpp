#include <opencv2/opencv.hpp>
#include "third_party/Doxa/Doxa/Sauvola.hpp"

cv::Mat removeShadowAndBinarize(const cv::Mat& input)
{
    if (input.empty())
        return {};

    cv::Mat gray;
    if (input.type() == CV_8UC3) {
        cv::cvtColor(input, gray, cv::COLOR_BGR2GRAY);
    }
    else if (input.type() == CV_8UC1) {
        gray = input.clone();
    }
    else {
        return {};
    }

    // 1. 미세 종이 질감/주름 노이즈 완화 (글씨 윤곽은 보존)
    cv::Mat smoothGray;
    cv::GaussianBlur(gray, smoothGray, cv::Size(3, 3), 0);

    // 2. 광역 배경 평탄화: 축소 후 큰 커널로 그림자/조명만 추출해 원본에서 나누기
    cv::Mat smallGray, smallBg, background, flattened;
    cv::resize(smoothGray, smallGray, cv::Size(), 0.25, 0.25, cv::INTER_AREA);
    cv::medianBlur(smallGray, smallBg, 31); // 원본 기준 약 125x125 커널 효과
    cv::resize(smallBg, background, gray.size(), 0, 0, cv::INTER_LINEAR);

    cv::divide(smoothGray, background, flattened, 255.0);

    if (!flattened.isContinuous())
        flattened = flattened.clone();

    // 3. Doxa Sauvola 이진화 (주름/배경 노이즈 억제를 위해 window=151, k=0.20 적용)
    const Doxa::Image source = Doxa::Image::Reference(
        flattened.cols,
        flattened.rows,
        flattened.ptr<Doxa::Pixel8>()
    );

    const Doxa::Parameters parameters({
        { "window", 101 },
        { "k", 0.14 }
    });

    const Doxa::Image binary = Doxa::Sauvola::ToBinaryImage(source, parameters);

    return cv::Mat(
        binary.height,
        binary.width,
        CV_8UC1,
        binary.data
    ).clone();
}
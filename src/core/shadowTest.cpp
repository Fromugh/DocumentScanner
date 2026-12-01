#include <opencv2/opencv.hpp>
#include "third_party/Doxa/Doxa/Sauvola.hpp"

// GUI에서 직접 호출할 통합 함수: 조명/그림자 평탄화 + Doxa Sauvola 이진화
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

    // 배경 평탄화 (그림자 제거)
    constexpr int bgKernel = 51;
    cv::Mat background;
    cv::Mat flattened;
    cv::medianBlur(gray, background, bgKernel);
    cv::divide(gray, background, flattened, 255.0);

    if (!flattened.isContinuous())
        flattened = flattened.clone();

    const Doxa::Image source = Doxa::Image::Reference(
        flattened.cols,
        flattened.rows,
        flattened.ptr<Doxa::Pixel8>()
    );

    const Doxa::Parameters parameters({
        { "window", 111 },
        { "k", 0.07 }
    });

    const Doxa::Image binary = Doxa::Sauvola::ToBinaryImage(source, parameters);

    return cv::Mat(
        binary.height,
        binary.width,
        CV_8UC1,
        binary.data
    ).clone();
}
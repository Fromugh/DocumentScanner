#include <opencv2/opencv.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace {
    constexpr double MIN_AREA_RATIO = 0.10;
    constexpr double APPROX_RATIO = 0.02;
    constexpr double RETRY_APPROX_RATIO = 0.03;
    constexpr double CANNY_LOW = 50;
    constexpr double CANNY_HIGH = 150;

    std::array<cv::Point2f, 4> orderPoints(const std::vector<cv::Point>& points)
    {
        std::array<cv::Point2f, 4> ordered;
        cv::Point2f center(0, 0);

        for (int i = 0; i < 4; ++i) {
            ordered[i] = cv::Point2f(
                static_cast<float>(points[i].x),
                static_cast<float>(points[i].y));
            center += ordered[i];
        }
        center *= 0.25f;

        std::sort(ordered.begin(), ordered.end(),
            [center](const cv::Point2f& a, const cv::Point2f& b) {
                return std::atan2(a.y - center.y, a.x - center.x)
                    < std::atan2(b.y - center.y, b.x - center.x);
            });

        auto topLeft = std::min_element(
            ordered.begin(), ordered.end(),
            [](const cv::Point2f& a, const cv::Point2f& b) {
                return a.x + a.y < b.x + b.y;
            });

        std::rotate(ordered.begin(), topLeft, ordered.end());
        return ordered;
    }

    bool getValidCorners(const std::vector<cv::Point>& polygon,
        std::array<cv::Point2f, 4>& corners)
    {
        if (polygon.size() != 4 || !cv::isContourConvex(polygon))
            return false;

        const auto candidate = orderPoints(polygon);
        for (int i = 0; i < 4; ++i) {
            if (cv::norm(candidate[i] - candidate[(i + 1) % 4]) < 20)
                return false;
        }

        corners = candidate;
        return true;
    }

    bool findDocumentCorners(const cv::Mat& input, std::array<cv::Point2f, 4>& corners)
    {
        if (input.empty() || input.cols < 32 || input.rows < 32)
            return false;

        cv::Mat gray;
        cv::cvtColor(input, gray, cv::COLOR_BGR2GRAY);

        const double scale = std::min(1.0, 1000.0 / std::max(input.cols, input.rows));
        cv::Mat smallGray, blurred, edges;
        cv::resize(gray, smallGray, cv::Size(), scale, scale, cv::INTER_AREA);

        cv::GaussianBlur(smallGray, blurred, cv::Size(5, 5), 0);
        cv::Canny(blurred, edges, CANNY_LOW, CANNY_HIGH);

        const cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5));
        cv::morphologyEx(edges, edges, cv::MORPH_CLOSE, kernel);

        cv::resize(edges, edges, input.size(), 0, 0, cv::INTER_NEAREST);
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(edges.clone(), contours, cv::RETR_LIST, cv::CHAIN_APPROX_SIMPLE);

        std::sort(contours.begin(), contours.end(),
            [](const auto& a, const auto& b) {
                return cv::contourArea(a) > cv::contourArea(b);
            });

        const double minArea = static_cast<double>(input.total()) * MIN_AREA_RATIO;
        std::vector<std::size_t> retryIndices;
        std::vector<cv::Point> polygon;

        for (std::size_t i = 0; i < contours.size(); ++i) {
            const auto& contour = contours[i];
            if (cv::contourArea(contour) < minArea)
                break;

            cv::approxPolyDP(contour, polygon, APPROX_RATIO * cv::arcLength(contour, true), true);
            if (getValidCorners(polygon, corners))
                return true;

            if (polygon.size() > 4)
                retryIndices.push_back(i);
        }

        for (const auto i : retryIndices) {
            const auto& contour = contours[i];
            cv::approxPolyDP(contour, polygon, RETRY_APPROX_RATIO * cv::arcLength(contour, true), true);
            if (getValidCorners(polygon, corners))
                return true;
        }

        return false;
    }

    cv::Mat correctPerspective(const cv::Mat& input, const std::array<cv::Point2f, 4>& corners)
    {
        if (input.empty())
            return {};

        const int width = static_cast<int>(std::ceil(std::max(
            cv::norm(corners[1] - corners[0]),
            cv::norm(corners[2] - corners[3]))));

        const int height = static_cast<int>(std::ceil(std::max(
            cv::norm(corners[3] - corners[0]),
            cv::norm(corners[2] - corners[1]))));

        if (width < 20 || height < 20)
            return {};

        const std::array<cv::Point2f, 4> destination = {
            cv::Point2f(0, 0),
            cv::Point2f(static_cast<float>(width - 1), 0),
            cv::Point2f(static_cast<float>(width - 1), static_cast<float>(height - 1)),
            cv::Point2f(0, static_cast<float>(height - 1))
        };

        const cv::Mat transform = cv::getPerspectiveTransform(corners.data(), destination.data());
        cv::Mat corrected;
        cv::warpPerspective(input, corrected, transform, cv::Size(width, height));
        return corrected;
    }
}

// GUI에서 직접 호출할 통합 함수: 문서 영역 검출 후 반듯하게 펴서 반환
cv::Mat detectDocument(const cv::Mat& input)
{
    if (input.empty())
        return {};

    std::array<cv::Point2f, 4> corners;
    if (findDocumentCorners(input, corners)) {
        cv::Mat corrected = correctPerspective(input, corners);
        if (!corrected.empty())
            return corrected;
    }

    // 문서 외곽선을 못 찾은 경우(꽉 찬 문서 촬영 등) 원본을 그대로 반환해 다음 단계로 넘김
    return input.clone();
}
#include <opencv2/opencv.hpp>
#include <opencv2/geometry.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace {
    constexpr double MIN_AREA_RATIO = 0.08;
    constexpr double CANNY_LOW = 25.0;
    constexpr double CANNY_HIGH = 85.0;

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
            if (cv::norm(candidate[i] - candidate[(i + 1) % 4]) < 30)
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

        const double scale = std::min(1.0, 800.0 / std::max(input.cols, input.rows));
        cv::Mat smallGray, blurred, edges;
        cv::resize(gray, smallGray, cv::Size(), scale, scale, cv::INTER_AREA);

        // 종이 주름과 나무 결 노이즈를 줄이기 위해 블러 강도 상향
        cv::medianBlur(smallGray, blurred, 7);
        cv::Canny(blurred, edges, CANNY_LOW, CANNY_HIGH);

        // 끊어진 외곽선을 강하게 연결
        const cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(9, 9));
        cv::morphologyEx(edges, edges, cv::MORPH_CLOSE, kernel);

        cv::resize(edges, edges, input.size(), 0, 0, cv::INTER_NEAREST);
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(edges.clone(), contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

        std::sort(contours.begin(), contours.end(),
            [](const auto& a, const auto& b) {
                return cv::contourArea(a) > cv::contourArea(b);
            });

        const double minArea = static_cast<double>(input.total()) * MIN_AREA_RATIO;
        const std::array<double, 5> epsilons = { 0.02, 0.03, 0.04, 0.05, 0.06 };

        for (const auto& contour : contours) {
            if (cv::contourArea(contour) < minArea)
                break;

            // 구겨진 종이의 안쪽 굴곡을 펴주기 위해 볼록 껍질(Convex Hull) 먼저 적용
            std::vector<cv::Point> hull;
            cv::convexHull(contour, hull);

            const double peri = cv::arcLength(hull, true);
            std::vector<cv::Point> polygon;

            for (double eps : epsilons) {
                cv::approxPolyDP(hull, polygon, eps * peri, true);
                if (getValidCorners(polygon, corners))
                    return true;
            }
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

    return input.clone();
}
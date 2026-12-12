#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace penta::plotting {

struct SubplotPixelRect {
    int x, y, width, height;
};

struct CompactSubplotRaster {
    int width, height;
    std::vector<unsigned char> pixels;
};

namespace compact_subplot_detail {

struct Span {
    int first, past;
};

struct Join {
    int position, previousEdge, nextEdge;
};

// Work with the occupied tile rectangles. A separator must divide adjacent
// plots and must not pass through a spanning plot on any row or column.
inline std::vector<Join> tileJoins(std::span<const SubplotPixelRect> panels,
                                  int extent, bool columns) {
    const auto axis = [columns](const auto& panel) -> Span {
        return columns ? Span{panel.x, panel.x + panel.width}
                       : Span{panel.y, panel.y + panel.height};
    };
    const auto crossAxis = [columns](const auto& panel) -> Span {
        return columns ? Span{panel.y, panel.y + panel.height}
                       : Span{panel.x, panel.x + panel.width};
    };
    std::vector<int> edges{0, extent};
    edges.reserve(2 + 2 * panels.size());
    for (const auto& panel : panels) {
        const auto span = axis(panel);
        edges.push_back(span.first);
        edges.push_back(span.past);
    }
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    std::vector<Join> joins;
    for (std::size_t i = 1; i + 1 < edges.size(); ++i) {
        const int edge = edges[i];
        if (std::any_of(panels.begin(), panels.end(), [&](const auto& panel) {
                const auto span = axis(panel);
                return span.first < edge && edge < span.past;
            })) continue;
        const bool adjacent = std::any_of(panels.begin(), panels.end(), [&](const auto& left) {
            if (axis(left).past != edge) return false;
            const auto a = crossAxis(left);
            return std::any_of(panels.begin(), panels.end(), [&](const auto& right) {
                if (axis(right).first != edge) return false;
                const auto b = crossAxis(right);
                return a.first < b.past && b.first < a.past;
            });
        });
        if (adjacent) joins.push_back({edge, edges[i - 1], edges[i + 1]});
    }
    return joins;
}

inline std::vector<Span> gutterCuts(const std::vector<unsigned char>& white,
                                    std::span<const Join> joins, int clearance, int tolerance) {
    if (joins.empty()) return {};
    std::vector<Span> bands;
    const int extent = static_cast<int>(white.size());
    int i = 0;
    while (i < extent) {
        if (!white[i]) {
            ++i;
            continue;
        }
        const int start = i++;
        while (i < extent && white[i]) ++i;
        if (start != 0 && i != extent && i - start > clearance) bands.push_back({start, i});
    }

    std::vector<Span> cuts;
    for (const auto& join : joins) {
        // The larger gap may sit just to one side of the join when a label in
        // another row uses the seam itself. Search only its immediate vicinity.
        const int localTolerance = std::min({tolerance,
            (join.position - join.previousEdge) / 8, (join.nextEdge - join.position) / 8});
        const int leftMidpoint = join.previousEdge + (join.position - join.previousEdge) / 2;
        const int rightMidpoint = join.position + (join.nextEdge - join.position) / 2;
        const Span* best = nullptr;
        int bestDistance = localTolerance + 1;
        for (const auto& band : bands) {
            // Keep the candidate in the neighboring tile margins. The two
            // midpoints give consecutive joins disjoint search regions.
            if (band.first < leftMidpoint || band.past > rightMidpoint) continue;
            const int distance = std::max({0, band.first - join.position, join.position - band.past});
            if (distance > localTolerance || distance >= bestDistance) continue;
            best = &band;
            bestDistance = distance;
        }
        if (!best) continue;
        const int first = best->first + clearance / 2;
        cuts.push_back({first, first + (best->past - best->first - clearance)});
    }
    return cuts;
}

inline std::vector<Span> retainedSpans(int extent, std::span<const Span> cuts) {
    std::vector<Span> retained;
    retained.reserve(cuts.size() + 1);
    int first = 0;
    for (const auto& cut : cuts) {
        if (first < cut.first) retained.push_back({first, cut.first});
        first = cut.past;
    }
    if (first < extent) retained.push_back({first, extent});
    return retained;
}

inline std::vector<Span> outerCuts(const std::vector<unsigned char>& white, int clearance) {
    const auto firstInk = std::find(white.begin(), white.end(), 0);
    if (firstInk == white.end()) return {};
    const auto lastInk = std::find(white.rbegin(), white.rend(), 0);
    const int first = static_cast<int>(firstInk - white.begin());
    const int trailing = static_cast<int>(lastInk - white.rbegin());
    std::vector<Span> cuts;
    if (first > clearance) cuts.push_back({0, first - clearance});
    if (trailing > clearance) {
        const int extent = static_cast<int>(white.size());
        cuts.push_back({extent - trailing + clearance, extent});
    }
    return cuts;
}

} // namespace compact_subplot_detail

// The raster is top-down RGB24, with an optional padded stride. A missing
// result means the input pixels should be kept. Compact spacing copies whole
// rows and columns without resampling. It trims white margins for a single
// panel and white internal gutters for a grid. Callers keep the original DPI.
inline std::optional<CompactSubplotRaster> compactSubplotRaster(
    const unsigned char* rgb, std::size_t bytesPerLine, int width, int height, int dpi,
    std::span<const SubplotPixelRect> panels, const std::atomic_bool* cancellation = nullptr) {
    using namespace compact_subplot_detail;
    if (!rgb || width < 2 || height < 2 || dpi < 1 || dpi > 1200 || panels.empty() ||
        bytesPerLine < static_cast<std::size_t>(width) * 3) return std::nullopt;
    if (std::any_of(panels.begin(), panels.end(), [&](const auto& panel) {
            return panel.x < 0 || panel.y < 0 || panel.x >= width || panel.y >= height ||
                   panel.width < 1 || panel.height < 1 ||
                   panel.width > width - panel.x || panel.height > height - panel.y;
        })) return std::nullopt;
    const auto columnJoins = tileJoins(panels, width, true);
    const auto rowJoins = tileJoins(panels, height, false);
    const bool single = panels.size() == 1;
    if (!single && columnJoins.empty() && rowJoins.empty()) return std::nullopt;

    const auto cancelled = [&] {
        return cancellation && cancellation->load(std::memory_order_relaxed);
    };
    std::vector<unsigned char> whiteRows(static_cast<std::size_t>(height), 1);
    std::vector<unsigned char> whiteColumns(static_cast<std::size_t>(width), 1);
    for (int row = 0; row < height; ++row) {
        if (cancelled()) return std::nullopt;
        const auto* pixel = rgb + static_cast<std::size_t>(row) * bytesPerLine;
        for (int col = 0; col < width; ++col, pixel += 3) {
            if (pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255) continue;
            whiteRows[row] = 0;
            whiteColumns[col] = 0;
        }
    }

    // About 10 mm between columns and 6 mm between rows at any export DPI.
    const auto pixelsAtDpi = [dpi](int pixelsAt180) {
        return std::max(1, static_cast<int>(std::lround(pixelsAt180 * dpi / 180.0)));
    };
    const int seamTolerance = pixelsAtDpi(20);
    const int outsideClearance = std::max(1, static_cast<int>(std::lround(2.0 * dpi / 25.4)));
    const auto columnCuts = single ? outerCuts(whiteColumns, outsideClearance)
        : gutterCuts(whiteColumns, columnJoins, pixelsAtDpi(70), seamTolerance);
    const auto rowCuts = single ? outerCuts(whiteRows, outsideClearance)
        : gutterCuts(whiteRows, rowJoins, pixelsAtDpi(45), seamTolerance);
    if (columnCuts.empty() && rowCuts.empty()) return std::nullopt;
    const auto removed = [](const auto& cuts) {
        int count = 0;
        for (const auto& cut : cuts) count += cut.past - cut.first;
        return count;
    };
    const int outputWidth = width - removed(columnCuts);
    const int outputHeight = height - removed(rowCuts);
    const auto sourceColumns = retainedSpans(width, columnCuts);
    const auto sourceRows = retainedSpans(height, rowCuts);
    CompactSubplotRaster result{outputWidth, outputHeight,
        std::vector<unsigned char>(static_cast<std::size_t>(outputWidth) * outputHeight * 3)};
    auto* output = result.pixels.data();
    for (const auto& rows : sourceRows) {
        for (int row = rows.first; row < rows.past; ++row) {
            if (cancelled()) return std::nullopt;
            const auto* source = rgb + static_cast<std::size_t>(row) * bytesPerLine;
            for (const auto& columns : sourceColumns) {
                const auto bytes = static_cast<std::size_t>(columns.past - columns.first) * 3;
                std::memcpy(output, source + static_cast<std::size_t>(columns.first) * 3, bytes);
                output += bytes;
            }
        }
    }
    return result;
}

} // namespace penta::plotting

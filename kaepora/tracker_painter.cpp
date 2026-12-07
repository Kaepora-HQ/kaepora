#include "tracker_painter.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPaintDevice>

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace {

constexpr int Across = 6;

constexpr qreal Faint = 0.3;
constexpr QColor Outline(0, 0, 0, 230);
constexpr QColor CountColor(255, 255, 255);
constexpr QColor FullColor(122, 227, 95);
constexpr QColor LabelColor(226, 230, 245);

struct Layout {
    QSize size;
    std::vector<QRect> boxes;
    std::vector<std::pair<QRect, QString>> labels;
};

struct Block {
    std::string name;
    int rows = 0;
    int columns = 0;
    std::set<int> labeledRows;
    int side = 0;
    int height = 0;
};

std::vector<int> ColumnOf(const std::vector<Block>& blocks, int between, int columns) {
    std::vector<int> best;
    int shortest = std::numeric_limits<int>::max();
    for (unsigned columnEndsAfterBlock = 0; columnEndsAfterBlock < 1u << (blocks.size() - 1); ++columnEndsAfterBlock) {
        if (std::popcount(columnEndsAfterBlock) != columns - 1) {
            continue;
        }
        std::vector<int> column = { 0 };
        std::vector<int> heights = { blocks.front().height };
        for (size_t i = 1; i < blocks.size(); ++i) {
            if (columnEndsAfterBlock >> (i - 1) & 1) {
                heights.push_back(blocks[i].height);
            } else {
                heights.back() += between + blocks[i].height;
            }
            column.push_back(int(heights.size()) - 1);
        }
        if (const int tallest = std::ranges::max(heights); tallest < shortest) {
            shortest = tallest;
            best = column;
        }
    }
    return best;
}

Layout LayOut(const TrackerLook& look, std::span<const CellView> cells) {
    const int gap = look.cell / 12;
    const int between = look.cell / 4;
    const int edge = look.cell / 4;
    const int labelHeight = look.cell * 3 / 10;
    const int width = Across * look.cell + (Across - 1) * gap;

    std::vector<Block> blocks;
    for (const CellView& cell : cells) {
        if (look.hidden.contains(cell.block)) {
            continue;
        }
        auto block = std::ranges::find(blocks, cell.block, &Block::name);
        if (block == blocks.end()) {
            block = blocks.insert(blocks.end(), { .name = cell.block });
        }
        block->rows = std::max(block->rows, cell.row + 1);
        block->columns = std::max(block->columns, int(std::ceil(cell.column)) + 1);
        if (!cell.label.empty()) {
            block->labeledRows.insert(cell.row);
        }
    }
    for (Block& block : blocks) {
        block.side = std::min(look.cell, (width - (block.columns - 1) * gap) / block.columns);
        block.height = block.rows * (block.side + gap) - gap + int(block.labeledRows.size()) * labelHeight;
    }

    const int columns = std::clamp(look.columns, 1, std::max(int(blocks.size()), 1));
    const std::vector<int> columnOf = blocks.empty() ? std::vector<int>() : ColumnOf(blocks, between, columns);
    Layout layout{ .boxes = std::vector<QRect>(cells.size()) };
    std::vector<int> tops(columns, edge);
    for (size_t b = 0; b < blocks.size(); ++b) {
        const Block& block = blocks[b];
        int& top = tops[columnOf[b]];
        const int left = edge + columnOf[b] * (width + between) +
                         (width - block.columns * block.side - (block.columns - 1) * gap) / 2;
        std::vector<int> rowTops;
        for (int row = 0; row < block.rows; ++row) {
            if (block.labeledRows.contains(row)) {
                top += labelHeight;
            }
            rowTops.push_back(top);
            top += block.side + gap;
        }
        for (size_t i = 0; i < cells.size(); ++i) {
            const CellView& cell = cells[i];
            if (cell.block != block.name) {
                continue;
            }
            const QRect box(left + qRound(cell.column * (block.side + gap)), rowTops[cell.row], block.side,
                            block.side);
            layout.boxes[i] = box;
            if (cell.label.empty()) {
                continue;
            }
            const QRect above(box.x() - gap, box.y() - labelHeight, block.side + 2 * gap, labelHeight);
            const QString label = QString::fromStdString(cell.label);
            if (!layout.labels.empty() && layout.labels.back().second == label &&
                layout.labels.back().first.intersects(above)) {
                layout.labels.back().first |= above;
            } else {
                layout.labels.emplace_back(above, label);
            }
        }
        top += between - gap;
    }
    layout.size = QSize(columns * width + (columns - 1) * between + 2 * edge,
                        std::ranges::max(tops) - (blocks.empty() ? 0 : between) + edge);
    return layout;
}

void Gray(QImage& image) {
    for (int y = 0; y < image.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int level = qGray(line[x]);
            line[x] = qRgba(level, level, level, qAlpha(line[x]));
        }
    }
}

void Multiply(QImage& image, const QColor& tint) {
    for (int y = 0; y < image.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x];
            line[x] = qRgba(qRed(pixel) * tint.red() / 255, qGreen(pixel) * tint.green() / 255,
                            qBlue(pixel) * tint.blue() / 255, qAlpha(pixel));
        }
    }
}

void DrawText(QPainter& painter, const QPainterPath& text, const QColor& fill, qreal outline) {
    painter.strokePath(text, QPen(Outline, outline, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.fillPath(text, fill);
}

void PaintPicture(QPainter& painter, const QRect& box, const CellView& cell, const QImage& picture) {
    const qreal ratio = painter.device()->devicePixelRatio();
    QImage shown = picture.scaled(box.size() * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                       .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (!cell.tint.empty()) {
        Multiply(shown, QColor::fromString(cell.tint));
    }
    if (!cell.lit) {
        Gray(shown);
    }
    shown.setDevicePixelRatio(ratio);
    const QSizeF size = shown.deviceIndependentSize();
    painter.setOpacity(cell.lit ? 1 : Faint);
    painter.drawImage(QPointF(box.x() + std::floor((box.width() - size.width()) / 2),
                              box.y() + std::floor((box.height() - size.height()) / 2)),
                      shown);
    painter.setOpacity(1);
}

void PaintCount(QPainter& painter, const QRect& box, int cell, int count, std::optional<int> total) {
    const QString text = total ? QString("%1/%2").arg(count).arg(*total) : QString::number(count);
    QFont font;
    font.setPixelSize(cell * 3 / 10);
    font.setBold(true);
    const QFontMetricsF metrics(font);
    QPainterPath path;
    path.addText(box.x() + box.width() + cell / 24.0 - metrics.horizontalAdvance(text),
                 box.y() + box.height() + cell / 12.0 - metrics.descent(), font, text);
    DrawText(painter, path, total && count >= *total ? FullColor : CountColor, cell * 0.075);
}

void PaintLabel(QPainter& painter, const QRect& box, const QString& label) {
    QFont font;
    font.setPixelSize(box.height() * 7 / 10);
    font.setWeight(QFont::DemiBold);
    const QFontMetricsF metrics(font);
    QPainterPath path;
    path.addText(box.x() + (box.width() - metrics.horizontalAdvance(label)) / 2, box.y() + metrics.ascent(), font,
                 label);
    DrawText(painter, path, LabelColor, box.height() * 0.15);
}

} // namespace

QSize TrackerSize(const TrackerLook& look, std::span<const CellView> cells) {
    return LayOut(look, cells).size;
}

std::vector<QRect> TrackerBoxes(const TrackerLook& look, std::span<const CellView> cells) {
    return LayOut(look, cells).boxes;
}

void PaintTracker(QPainter& painter, const TrackerLook& look, std::span<const CellView> cells,
                  const QHash<QString, QImage>& pictures) {
    const Layout layout = LayOut(look, cells);
    painter.save();
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(QRect(QPoint(), layout.size), look.background);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setRenderHint(QPainter::Antialiasing);
    for (size_t i = 0; i < cells.size(); ++i) {
        const QRect& box = layout.boxes[i];
        if (box.isEmpty()) {
            continue;
        }
        const CellView& cell = cells[i];
        if (const auto picture = pictures.find(QString::fromStdString(cell.picture)); picture != pictures.end()) {
            PaintPicture(painter, box, cell, *picture);
        }
        if (cell.count > 0) {
            PaintCount(painter, box, look.cell, *cell.count, cell.total);
        }
    }
    for (const auto& [box, label] : layout.labels) {
        PaintLabel(painter, box, label);
    }
    painter.restore();
}

#include <vizkit/topology/EffectLayer.h>
#include <QHash>
#include <QImage>
#include <QMap>
#include <QPainter>
#include <QPolygonF>
#include <QSet>
#include <QtMath>
#include <array>
#include <cmath>
#include <set>

namespace vizkit { namespace topology {
namespace {

constexpr qreal nodeRadius = 54.;
constexpr qreal linkRadius = 26.;
constexpr int tileSize = 32;
constexpr int margin = tileSize;

struct HeatNode {
    QPointF center;
    qreal heat;
    QRectF bounds() const {
        return QRectF(center, center).adjusted(-nodeRadius, -nodeRadius, nodeRadius, nodeRadius);
    }
};

struct HeatLink {
    QPainterPath path;
    QList<QPolygonF> parts;
    QRectF bounds;
    qreal heat;
};

const std::array<QRgb, 256>& heatPalette() {
    static const auto palette = [] {
        std::array<QRgb, 256> colors{};
        const QColor green(48, 186, 112), yellow(254, 210, 55), red(237, 70, 38);
        for (int i = 0; i < 256; ++i) {
            const qreal value = i / 255.;
            const bool warm = value >= .55;
            const auto& a = warm ? yellow : green;
            const auto& b = warm ? red : yellow;
            const qreal t = warm ? (value - .55) / .45 : qMax(0., (value - .20) / .35);
            const auto mix = [t](int x, int y) { return qRound(x + (y - x) * t); };
            colors[i] = qPremultiply(qRgba(mix(a.red(), b.red()), mix(a.green(), b.green()),
                                           mix(a.blue(), b.blue()), qRound(192 * value * value)));
        }
        return colors;
    }();
    return palette;
}

} // namespace

struct HeatField::State {
    struct Tile {
        QSet<quint64> nodes;
        QSet<quint64> links;
        QRect dirty;
    };
    using Members = QSet<quint64> Tile::*;

    QMap<quint64, HeatNode> nodes;
    QMap<quint64, HeatLink> links;
    std::array<std::multiset<qreal>, 4> extents;
    QHash<int, Tile> tiles;
    QSet<int> dirtyTiles;
    QRectF bounds;
    qreal step = 2.;
    QImage image;
    bool dirty = false;

    void mark(const QRectF& area, quint64 id, Members members, bool add) {
        if (image.isNull()) return;
        const QRectF clipped = area.intersected(bounds);
        if (clipped.isEmpty()) return;
        const QRect pixels = QRectF((clipped.topLeft() - bounds.topLeft()) / step,
                                    clipped.size() / step).toAlignedRect().intersected(image.rect());
        if (pixels.isEmpty()) return;
        const int stride = (image.width() + tileSize - 1) / tileSize;
        for (int y = pixels.top() / tileSize; y <= pixels.bottom() / tileSize; ++y) {
            for (int x = pixels.left() / tileSize; x <= pixels.right() / tileSize; ++x) {
                const int key = y * stride + x;
                Tile& tile = tiles[key];
                if (add) (tile.*members).insert(id);
                else (tile.*members).remove(id);
                tile.dirty |= pixels.intersected(QRect(x * tileSize, y * tileSize, tileSize, tileSize));
                dirtyTiles.insert(key);
            }
        }
    }

    void change(quint64 id, Members members, const QRectF& before, const QRectF& after) {
        dirty = true;
        const auto changeExtent = [this](const QRectF& area, bool add) {
            const std::array<qreal, 4> edges{{area.left(), area.top(), area.right(), area.bottom()}};
            for (int i = 0; i < 4; ++i) {
                auto& values = extents[i];
                if (add) values.insert(edges[i]);
                else values.erase(values.find(edges[i]));
            }
        };
        if (before.left() != after.left() || before.right() != after.right() ||
            before.top() != after.top() || before.bottom() != after.bottom()) {
            if (!before.isEmpty()) {
                changeExtent(before, false);
                mark(before, id, members, false);
            }
            if (!after.isEmpty()) changeExtent(after, true);
        }
        if (!after.isEmpty()) mark(after, id, members, true);
    }

    void rasterize(const Tile& tile) {
        const QRect pixels = tile.dirty;
        const QRectF sceneArea(bounds.topLeft() + QPointF(pixels.topLeft()) * step,
                               QSizeF(pixels.size()) * step);
        QVector<float> field(pixels.width() * pixels.height(), 0.f);
        auto* cells = field.data();
        const auto splat = [&](QPointF a, QPointF b, qreal radius, qreal heat) {
            const QPointF start = (a - bounds.topLeft()) / step;
            const QPointF end = (b - bounds.topLeft()) / step;
            const QPointF delta = end - start;
            const qreal lengthSquared = QPointF::dotProduct(delta, delta);
            const qreal inverseLengthSquared = lengthSquared > 0. ? 1. / lengthSquared : 0.;
            const qreal reach = radius / step, inverseRadiusSquared = 1. / (reach * reach);
            const int left = qMax(pixels.left(), qFloor(qMin(start.x(), end.x()) - reach));
            const int right = qMin(pixels.right(), qCeil(qMax(start.x(), end.x()) + reach));
            const int top = qMax(pixels.top(), qFloor(qMin(start.y(), end.y()) - reach));
            const int bottom = qMin(pixels.bottom(), qCeil(qMax(start.y(), end.y()) + reach));
            for (int y = top; y <= bottom; ++y) {
                float* row = cells + (y - pixels.top()) * pixels.width();
                for (int x = left; x <= right; ++x) {
                    const QPointF offset(x + .5 - start.x(), y + .5 - start.y());
                    const qreal along = qBound(0., QPointF::dotProduct(offset, delta) * inverseLengthSquared, 1.);
                    const QPointF distance = offset - delta * along;
                    const qreal falloff = 1. - QPointF::dotProduct(distance, distance) * inverseRadiusSquared;
                    if (falloff > 0.) {
                        auto& cell = row[x - pixels.left()];
                        cell = qMax(cell, float(heat * falloff * falloff * (3. - 2. * falloff)));
                    }
                }
            }
        };
        // Recombine overlapping contributors, including those underneath a moved link.
        for (const quint64 id : tile.nodes) {
            const auto& node = nodes.constFind(id).value();
            if (node.bounds().intersects(sceneArea)) splat(node.center, node.center, nodeRadius, node.heat);
        }
        for (const quint64 id : tile.links) {
            const auto& link = links.constFind(id).value();
            if (!link.bounds.intersects(sceneArea)) continue;
            for (const auto& part : link.parts)
                for (int i = 1; i < part.size(); ++i) splat(part[i - 1], part[i], linkRadius, link.heat);
        }
        const auto& palette = heatPalette();
        for (int y = pixels.top(); y <= pixels.bottom(); ++y) {
            auto* output = reinterpret_cast<QRgb*>(image.scanLine(y)) + pixels.left();
            const auto* row = cells + (y - pixels.top()) * pixels.width();
            for (int x = 0; x < pixels.width(); ++x) output[x] = palette[qRound(row[x] * 255.)];
        }
    }

    void refresh() {
        if (!dirty) return;
        dirty = false;
        if (extents[0].empty()) {
            image = {};
            bounds = {};
            tiles.clear();
            dirtyTiles.clear();
            return;
        }
        const QRectF extent(QPointF(*extents[0].begin(), *extents[1].begin()),
                            QPointF(*extents[2].rbegin(), *extents[3].rbegin()));
        const qreal nextStep = qMax(2., qMax(extent.width() / 768., extent.height() / 512.));
        // A padded raster keeps the sampling grid fixed during local motion,
        // including moves of the contributors at the edge of the field.
        if (image.isNull() || !bounds.contains(extent) || (nextStep < step && (nextStep == 2. || nextStep < step * .75))) {
            step = nextStep;
            const QSize size(qCeil(extent.width() / step) + 2 * margin, qCeil(extent.height() / step) + 2 * margin);
            bounds = QRectF(extent.topLeft() - QPointF(margin * step, margin * step), QSizeF(size) * step);
            image = QImage(size, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            tiles.clear();
            dirtyTiles.clear();
            for (auto node = nodes.cbegin(); node != nodes.cend(); ++node)
                mark(node->bounds(), node.key(), &Tile::nodes, true);
            for (auto link = links.cbegin(); link != links.cend(); ++link)
                mark(link->bounds, link.key(), &Tile::links, true);
        }
        for (const int key : qAsConst(dirtyTiles)) {
            auto tile = tiles.find(key);
            rasterize(tile.value());
            if (tile->nodes.isEmpty() && tile->links.isEmpty())
                tiles.erase(tile);
            else
                tile->dirty = {};
        }
        dirtyTiles.clear();
    }
};

HeatField::HeatField() : data_(new State) {}
HeatField::~HeatField() = default;

void HeatField::setNode(quint64 id, const QPointF& center, qreal heat) {
    if (!(heat > 0.) || !std::isfinite(center.x()) || !std::isfinite(center.y())) {
        removeNode(id);
        return;
    }
    const HeatNode node{center, qMin(heat, 1.)};
    const auto old = data_->nodes.constFind(id);
    if (old != data_->nodes.cend() && old->center == node.center && old->heat == node.heat) return;
    data_->change(id, &State::Tile::nodes, old == data_->nodes.cend() ? QRectF() : old->bounds(), node.bounds());
    data_->nodes.insert(id, node);
}

void HeatField::setLink(quint64 id, const QPainterPath& path, qreal heat) {
    if (!(heat > 0.) || path.isEmpty()) {
        removeLink(id);
        return;
    }
    heat = qMin(heat, 1.);
    auto old = data_->links.find(id);
    if (old != data_->links.end()) {
        if (old->path == path) {
            if (old->heat != heat) {
                old->heat = heat;
                data_->change(id, &State::Tile::links, old->bounds, old->bounds);
            }
            return;
        }
    }
    const QRectF bounds = path.controlPointRect().adjusted(-linkRadius, -linkRadius, linkRadius, linkRadius);
    data_->change(id, &State::Tile::links, old == data_->links.end() ? QRectF() : old->bounds, bounds);
    data_->links.insert(id, {path, path.toSubpathPolygons(), bounds, heat});
}

void HeatField::removeNode(quint64 id) {
    auto it = data_->nodes.find(id);
    if (it == data_->nodes.end()) return;
    data_->change(id, &State::Tile::nodes, it->bounds(), {});
    data_->nodes.erase(it);
}

void HeatField::removeLink(quint64 id) {
    auto it = data_->links.find(id);
    if (it == data_->links.end()) return;
    data_->change(id, &State::Tile::links, it->bounds, {});
    data_->links.erase(it);
}

void HeatField::clear() {
    data_->nodes.clear();
    data_->links.clear();
    data_->extents = {};
    data_->dirty = true;
    data_->refresh();
}

void HeatField::paint(QPainter& painter, const QRectF& visible) const {
    data_->refresh();
    if (data_->image.isNull() || !visible.intersects(data_->bounds)) return;
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(data_->bounds, data_->image);
    painter.restore();
}

}} // namespace vizkit::topology

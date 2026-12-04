#include <vizkit/topology/EffectLayer.h>
#include <QImage>
#include <QMap>
#include <QPainter>
#include <QPolygonF>
#include <QtMath>
#include <array>
#include <cmath>

namespace vizkit { namespace topology {
namespace {

constexpr qreal nodeRadius = 54.;
constexpr qreal linkRadius = 26.;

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
    QMap<quint64, HeatNode> nodes;
    QMap<quint64, HeatLink> links;
    QRectF bounds, dirtyBounds;
    qreal step = 2.;
    QImage image;

    void rasterize(const QRect& pixels) {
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
        // Recombine every contributor in the region, including those underneath a moved link.
        for (const auto& node : qAsConst(nodes))
            if (node.bounds().intersects(sceneArea)) splat(node.center, node.center, nodeRadius, node.heat);
        for (const auto& link : qAsConst(links)) {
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
        QRectF extent;
        for (const auto& node : qAsConst(nodes)) extent |= node.bounds();
        for (const auto& link : qAsConst(links)) extent |= link.bounds;
        if (extent.isEmpty()) {
            image = {};
            bounds = dirtyBounds = {};
            return;
        }
        const qreal nextStep = qMax(2., qMax(extent.width() / 768., extent.height() / 512.));
        const QSize size(qCeil(extent.width() / nextStep), qCeil(extent.height() / nextStep));
        QRect pixels;
        if (size != image.size() || nextStep != step || extent.x() != bounds.x() || extent.y() != bounds.y()) {
            step = nextStep;
            bounds = QRectF(extent.topLeft(), QSizeF(size) * step);
            image = QImage(size, QImage::Format_ARGB32_Premultiplied);
            pixels = image.rect();
        } else {
            const QRectF area = dirtyBounds.intersected(bounds);
            pixels = QRectF((area.topLeft() - bounds.topLeft()) / step, area.size() / step)
                         .toAlignedRect().intersected(image.rect());
        }
        if (!pixels.isEmpty()) rasterize(pixels);
        dirtyBounds = {};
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
    if (old != data_->nodes.cend()) {
        if (old->center == node.center && old->heat == node.heat) return;
        data_->dirtyBounds |= old->bounds();
    }
    data_->dirtyBounds |= node.bounds();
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
                data_->dirtyBounds |= old->bounds;
            }
            return;
        }
        data_->dirtyBounds |= old->bounds;
    }
    const QRectF bounds = path.controlPointRect().adjusted(-linkRadius, -linkRadius, linkRadius, linkRadius);
    data_->dirtyBounds |= bounds;
    data_->links.insert(id, {path, path.toSubpathPolygons(), bounds, heat});
}

void HeatField::removeNode(quint64 id) {
    auto it = data_->nodes.find(id);
    if (it == data_->nodes.end()) return;
    data_->dirtyBounds |= it->bounds();
    data_->nodes.erase(it);
}

void HeatField::removeLink(quint64 id) {
    auto it = data_->links.find(id);
    if (it == data_->links.end()) return;
    data_->dirtyBounds |= it->bounds;
    data_->links.erase(it);
}

void HeatField::clear() {
    data_->nodes.clear();
    data_->links.clear();
    data_->bounds = data_->dirtyBounds = {};
    data_->image = {};
}

void HeatField::paint(QPainter& painter, const QRectF& visible) const {
    if (!data_->dirtyBounds.isEmpty()) data_->refresh();
    if (data_->image.isNull() || !visible.intersects(data_->bounds)) return;
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(data_->bounds, data_->image);
    painter.restore();
}

}} // namespace vizkit::topology

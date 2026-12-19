#include "rendering/artwork.h"
#include <QPaintEngine>
#include <QPainterPathStroker>
#include <algorithm>

namespace trace {
namespace {
// Record the same vector primitives as export, without a pixel grid or screen zoom.
class InkEngine final : public QPaintEngine {
public:
    InkEngine() : QPaintEngine(AllFeatures) {}
    bool begin(QPaintDevice *) override { return true; }
    bool end() override { return true; }
    Type type() const override { return User; }
    void updateState(const QPaintEngineState &) override {}
    QPainterPath ink;
    void record(QPainterPath path) {
        const auto *p=painter();
        if (p->opacity()<=0 || path.isEmpty()) return;
        if (p->hasClipping()) path=path.intersected(p->clipPath());
        path=p->worldTransform().map(path);
        ink=ink.isEmpty()?path:ink.united(path);
    }
    void drawPath(const QPainterPath &path) override {
        const auto *p=painter();
        if (p->brush().style()!=Qt::NoBrush && p->brush().color().alpha()) record(path);
        const auto pen=p->pen();
        if (pen.style()!=Qt::NoPen && pen.color().alpha())
            record(QPainterPathStroker(pen).createStroke(path));
    }
    void drawPixmap(const QRectF &rect,const QPixmap &,const QRectF &) override {
        QPainterPath path;
        path.addRect(rect);
        record(path);
    }
};

class InkDevice final : public QPaintDevice {
public:
    mutable InkEngine engine;
    QPaintEngine *paintEngine() const override { return &engine; }
    int metric(PaintDeviceMetric m) const override {
        switch(m) {
        case PdmWidth: case PdmHeight: return 32768;
        case PdmDepth: return 32;
        case PdmDevicePixelRatio: return 1;
        case PdmDevicePixelRatioScaled: return int(devicePixelRatioFScale());
        default: return 96;
        }
    }
};
}

// Every step is rigid. For copies i and j we only need to test the
// original against step j-i. Ignore overlap internal to one selection.
bool arrayOverlaps(const Document &doc,const QVector<QTransform> &steps)
{
    struct Footprint { QPainterPath area; QRectF bounds; };
    QVector<Footprint> originals;
    QRectF extent;
    for (const auto &item:doc.items) {
        if (!item.selected || item.objectOpacity<=0) continue;
        InkDevice recorder;
        QPainter painter(&recorder);
        ArtworkRenderer::paintItem(&painter,item);
        painter.end();
        auto area=std::move(recorder.engine.ink);
        if (area.isEmpty()) continue;
        const auto box=area.boundingRect();
        extent=extent.united(box);
        originals.append(Footprint{area,box});
    }
    std::sort(originals.begin(),originals.end(),[](const auto &a,const auto &b){
        return a.bounds.left()<b.bounds.left();
    });
    QVector<double> right;
    for (const auto &a:originals)
        right.append(right.isEmpty()?a.bounds.right():qMax(right.last(),a.bounds.right()));
    for (const auto &step:steps) {
        if (!extent.intersects(step.mapRect(extent))) continue;
        for (const auto &source:originals) {
            const auto box=step.mapRect(source.bounds);
            auto i=std::upper_bound(right.cbegin(),right.cend(),box.left())-right.cbegin();
            QPainterPath moved;
            for (;i<originals.size() && originals[i].bounds.left()<box.right();++i) {
                const auto &candidate=originals[i];
                if (!candidate.bounds.intersects(box)) continue;
                if (moved.isEmpty()) moved=step.map(source.area);
                if (!moved.intersects(candidate.area)) continue;
                const auto common=moved.intersected(candidate.area).boundingRect();
                if (common.width()>1e-7 && common.height()>1e-7) return true;
            }
        }
    }
    return false;
}

} // namespace trace

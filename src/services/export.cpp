#include "services/export.h"
#include <QSaveFile>
#include <QFileInfo>
#include <QDir>
#include <QPainter>
#include <QtMath>
#include <QBuffer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QImage>
#include <QPdfWriter>
#include <QPageSize>
#include <QSvgGenerator>
#include "rendering/artwork.h"

namespace trace {
static bool exportCutSvg(const Document &doc,const QList<const Item *> &items,const QString &path,
                         QRectF bounds,const QString &title,bool transparent)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    QXmlStreamWriter out(&file);
    out.writeStartDocument();
    out.writeStartElement("svg");
    out.writeDefaultNamespace("http://www.w3.org/2000/svg");
    out.writeNamespace("http://www.w3.org/1999/xlink","xlink");
    const auto w=QString::number(bounds.width(),'g',15),h=QString::number(bounds.height(),'g',15);
    out.writeAttribute("width",w);
    out.writeAttribute("height",h);
    out.writeAttribute("viewBox","0 0 "+w+" "+h);
    out.writeTextElement("title",title);
    if (!transparent) {
        out.writeEmptyElement("rect");
        out.writeAttribute("width",w);
        out.writeAttribute("height",h);
        out.writeAttribute("fill","white");
    }
    for (qsizetype i=0;i<items.size();) {
        const auto &item=*items.at(i);
        const auto prefix=QStringLiteral("part%1-").arg(i);
        const bool clipped=!item.clip.isEmpty();
        if (clipped) {
            QStringList points;
            const auto map=item.localToScene();
            for (const auto &vertex:item.clip) {
                const auto p=map.map(vertex)-bounds.topLeft();
                points.append(QString::number(p.x(),'g',15)+","+QString::number(p.y(),'g',15));
            }
            out.writeStartElement("clipPath");
            out.writeAttribute("id",prefix+"mask");
            out.writeEmptyElement("polygon");
            out.writeAttribute("points",points.join(' '));
            out.writeEndElement();
            out.writeStartElement("g");
            out.writeAttribute("clip-path","url(#"+prefix+"mask)");
        }
        QByteArray data;
        QBuffer buffer(&data);
        if (!buffer.open(QIODevice::WriteOnly)) return false;
        QSvgGenerator generator;
        generator.setOutputDevice(&buffer);
        generator.setResolution(96);
        generator.setSize(bounds.size().toSize().expandedTo({1,1}));
        generator.setViewBox(QRectF(QPointF(),bounds.size()));
        QPainter painter;
        if (!painter.begin(&generator)) return false;
        painter.translate(-bounds.topLeft());
        do {
            ArtworkRenderer::paintItem(&painter,*items.at(i++));
        } while (!clipped && i<items.size() && items.at(i)->clip.isEmpty());
        if (!painter.end()) return false;
        QXmlStreamReader xml(data);
        if (!xml.readNextStartElement() || xml.name()!=u"svg") return false;
        // Copy only the generated SVG contents. Scope paint-server IDs to this run.
        int depth=0;
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isStartElement()) {
                if (!depth && (xml.name()==u"title" || xml.name()==u"desc")) {
                    xml.skipCurrentElement();
                    continue;
                }
                ++depth;
                out.writeStartElement(xml.qualifiedName().toString());
                for (const auto &attr:xml.attributes()) {
                    auto value=attr.value().toString();
                    if (attr.name()==u"id") value.prepend(prefix);
                    else if (attr.name()==u"href" && value.startsWith('#')) value.insert(1,prefix);
                    else if (value.startsWith("url(#")) value.insert(5,prefix);
                    out.writeAttribute(attr.qualifiedName().toString(),value);
                }
            } else if (xml.isEndElement()) {
                if (!depth) break;
                --depth;
                out.writeEndElement();
            } else if (xml.isCharacters()) out.writeCharacters(xml.text().toString());
        }
        if (xml.hasError() || depth) return false;
        if (clipped) out.writeEndElement();
    }
    out.writeEndElement();
    out.writeEndDocument();
    return !out.hasError() && file.commit();
}

bool writeArtwork(const Document &document,const QString &title,
                  const QString &path, const QString &scope, int dpi, bool transparentBackground,
                       const QRectF &crop)
{
    QRectF bounds;
    if (scope == "crop") bounds = crop.normalized();
    else if (scope == "selection") bounds = document.selectionBounds();
    else if (scope == "content" || scope == "all") {
        bounds = document.contentBounds();
        if (!bounds.isEmpty()) bounds = bounds.adjusted(-8,-8,8,8);
    } else return false;
    // Miter tips can extend beyond the half-width padding used for selection.
    if (scope!="crop" && !bounds.isEmpty()) {
        for (const auto &item:document.items) {
            if (!document.isVisible(item) || (scope=="selection" && !item.selected) ||
                item.kind==Kind::Text || item.kind==Kind::Formula || item.isSessionSymbol()) continue;
            auto mixed=ArtworkRenderer::mixedStrokeBounds(item);
            if (!mixed.isEmpty()) {
                if (!item.clip.isEmpty())
                    mixed=mixed.intersected(item.localToScene().map(QPolygonF(item.clip)).boundingRect());
                if (!mixed.isEmpty()) bounds=bounds.united(mixed.adjusted(-1,-1,1,1));
                continue;
            }
            const auto stroke=item.lineStyle;
            if (stroke.value("cap")=="round" || stroke.value("pattern")=="none") continue;
            const double width=item.width*(stroke.value("pattern")=="double"?2.7:1.);
            if (width<=0) continue;
            auto outline=item.scenePath();
            if (outline.elementCount()<3) continue;
            if (item.kind==Kind::Path && item.edges.isEmpty() && item.points.size()>2 &&
                item.points.first()==item.points.last()) outline.closeSubpath();
            QPainterPathStroker pen;
            pen.setWidth(width);
            pen.setJoinStyle(Qt::MiterJoin);
            pen.setCapStyle(stroke.value("cap")=="square"?Qt::SquareCap:Qt::FlatCap);
            auto ink=pen.createStroke(outline).boundingRect();
            if (!item.clip.isEmpty())
                ink=ink.intersected(item.localToScene().map(QPolygonF(item.clip)).boundingRect());
            if (!ink.isEmpty()) bounds=bounds.united(ink.adjusted(-1,-1,1,1));
        }
    }
    if (bounds.isEmpty() || !qIsFinite(bounds.left()) || !qIsFinite(bounds.top()) ||
        !qIsFinite(bounds.width()) || !qIsFinite(bounds.height()) ||
        bounds.width()>1000000 || bounds.height()>1000000) return false;

    const QFileInfo info(path);
    info.dir().mkpath(QStringLiteral("."));
    const QString suffix = info.suffix().toLower();

    if (!QStringList{"svg","pdf","png","jpg","jpeg"}.contains(suffix) || dpi < 1 || dpi > 9600)
        return false;
    if (transparentBackground && (suffix=="jpg" || suffix=="jpeg")) return false;
    QPainter painter;
    auto render = [&] {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipRect(bounds);
        for (const Item &item : document.items)
            if (document.isVisible(item) && (scope != "selection" || item.selected))
                ArtworkRenderer::paintItem(&painter,item);
    };
    if (suffix == QLatin1String("svg")) {
        // QSvgGenerator ignores painter clipping. Wrap clipped runs in native SVG
        // clip paths, preserving vector geometry, transparency and stacking order.
        QList<const Item *> visible;
        bool hasCuts=false;
        for (const auto &item:document.items) {
            if (!document.isVisible(item) || (scope=="selection" && !item.selected)) continue;
            visible.append(&item);
            hasCuts |= !item.clip.isEmpty();
        }
        if (hasCuts) return exportCutSvg(document,visible,path,bounds,title,transparentBackground);
        QSvgGenerator generator;
        generator.setFileName(path);
        generator.setSize(bounds.size().toSize());
        generator.setViewBox(QRect(QPoint(0, 0), bounds.size().toSize()));
        generator.setResolution(96);
        generator.setTitle(title);
        if (!painter.begin(&generator))
            return false;
        if (!transparentBackground) painter.fillRect(QRectF(QPointF(0, 0), bounds.size()), Qt::white);
        painter.translate(-bounds.topLeft());
        render();
        painter.end();
        return true;
    }

    if (suffix == QLatin1String("pdf")) {
        QPdfWriter writer(path);
        writer.setResolution(96);
        writer.setPageSize(QPageSize(bounds.size() * 72.0 / 96.0, QPageSize::Point));
        writer.setPageMargins(QMarginsF());
        if (!painter.begin(&writer))
            return false;
        if (!transparentBackground) painter.fillRect(QRectF(QPointF(0, 0), bounds.size()), Qt::white);

        painter.translate(-bounds.topLeft());
        render();
        painter.end();
        return true;
    }

    const double scale = dpi / 96.0;
    if (bounds.width()*scale > 32767 || bounds.height()*scale > 32767 ||
        bounds.width()*bounds.height()*scale*scale > 64000000) return false;
    QImage image(QSize(qCeil(bounds.width()*scale),qCeil(bounds.height()*scale)), QImage::Format_ARGB32_Premultiplied);
    image.setDotsPerMeterX(qRound(dpi / 0.0254));
    image.setDotsPerMeterY(qRound(dpi / 0.0254));
    image.fill(transparentBackground ? Qt::transparent : Qt::white);
    if (!painter.begin(&image))
        return false;
    painter.scale(scale, scale);
    painter.translate(-bounds.topLeft());
    render();
    painter.end();
    return image.save(path, suffix == "png" ? "PNG" : "JPG");
}

}

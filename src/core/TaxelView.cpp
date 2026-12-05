#include "TaxelView.h"

#include "Tactile.h"

#include <QPainter>
#include <QPainterPath>

#include <cmath>

using namespace Tactile;

TaxelView::TaxelView(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

void TaxelView::setModel(TactileModel *m)
{
    if (m == m_model)
        return;
    if (m_model)
        disconnect(m_model, nullptr, this, nullptr);
    m_model = m;
    if (m) {
        connect(m, &TactileModel::taxelsChanged, this, [this]() { update(); });
        connect(m, &TactileModel::mapChanged, this, [this]() { update(); });
    }
    emit modelChanged();
    update();
}

#define SETTER(name, member, type)        \
    void TaxelView::name(type v)          \
    {                                     \
        if (member == v)                  \
            return;                       \
        member = v;                       \
        emit styleChanged();              \
        update();                         \
    }
SETTER(setScaleMode, m_scaleMode, int)
SETTER(setShowArrows, m_arrows, bool)
SETTER(setShowIndex, m_index, bool)
SETTER(setBackgroundColor, m_bg, const QColor &)
SETTER(setTextColor, m_text, const QColor &)
#undef SETTER

void TaxelView::paint(QPainter *p)
{
    p->setRenderHint(QPainter::Antialiasing);
    p->fillRect(boundingRect(), m_bg);
    if (!m_model)
        return;
    const QVector<double> &v = m_model->taxelValues();
    const bool has = v.size() == 3 * Taxels;
    double fzMax = 0;
    for (int i = 0; has && i < Taxels; ++i)
        fzMax = qMax(fzMax, v[3 * i + 2]);
    const double denom = m_scaleMode == 0 ? qMax(fzMax, 10.0) : 255.0;

    const qreal legendW = 46;
    const QRectF area = boundingRect().adjusted(6, 6, -legendW - 6, -6);
    paintLegend(p, QRectF(area.right() + 10, area.top() + 8, 12, area.height() - 16), denom);

    const TaxelMap &map = m_model->map();
    if (!map.valid()) {
        paintGrid(p, v, has, denom);
        return;
    }
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (const TaxelMap::Taxel &t : map.taxels) {
        x0 = qMin(x0, t.x);
        x1 = qMax(x1, t.x);
        y0 = qMin(y0, t.y);
        y1 = qMax(y1, t.y);
    }
    x0 -= 1.5;
    x1 += 1.5;
    y0 -= 1.5;
    y1 += 1.5;
    const double scale = qMin(area.width() / (x1 - x0), area.height() / (y1 - y0));
    const QPointF c = area.center();
    const double mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    // seen from +z (PXSR camera at (0, 0, 24)): x to the right, y up
    auto toPx = [&](double x, double y) { return QPointF(c.x() + (x - mx) * scale, c.y() - (y - my) * scale); };

    const bool dense = map.interp.size() >= 400;
    const double k = dense ? 1.0 : 4.0; // only the 52 taxels: bigger dots
    p->setPen(Qt::NoPen);
    auto dot = [&](double x, double y, double fx, double fy, double fz) {
        const double r = qMin(0.09 * (1 + fz / 255.0 * 3), 0.27) * k * scale;
        p->setBrush(fz <= 0 ? zeroColor() : scaleColor(fz / denom));
        p->drawEllipse(toPx(x + 0.09 * fx / 255.0, y + 0.09 * fy / 255.0), r, r);
    };
    for (const TaxelMap::Interp &ip : map.interp) {
        double fx = 0, fy = 0, fz = 0;
        if (has) {
            for (int j = 0; j < 4; ++j) {
                fx += ip.w[j] * v[3 * ip.n[j]];
                fy += ip.w[j] * v[3 * ip.n[j] + 1];
                fz += ip.w[j] * v[3 * ip.n[j] + 2];
            }
        }
        dot(ip.x, ip.y, fx, fy, std::fabs(fz));
    }
    for (int i = 0; i < Taxels; ++i) {
        const TaxelMap::Taxel &t = map.taxels[i];
        dot(t.x, t.y, has ? v[3 * i] : 0, has ? v[3 * i + 1] : 0, has ? v[3 * i + 2] : 0);
    }

    // shear: tangential part of R * (fx, fy, fz), seen from above
    if (m_arrows && has) {
        QPen pen(QColor(255, 255, 255, 220), qMax(1.0, scale * 0.07));
        pen.setCapStyle(Qt::RoundCap);
        p->setPen(pen);
        for (int i = 0; i < Taxels; ++i) {
            const double fx = v[3 * i], fy = v[3 * i + 1], fz = v[3 * i + 2];
            const double mag = std::sqrt(fx * fx + fy * fy);
            if (fz <= 0 || mag < 1)
                continue;
            const double *R = map.taxels[i].R;
            double sx = R[0] * fx + R[3] * fy, sy = R[1] * fx + R[4] * fy;
            const double sl = std::sqrt(sx * sx + sy * sy);
            if (sl < 1e-9)
                continue;
            const double len = qMin(mag / 25.0, 2.5);
            sx = sx / sl * len;
            sy = sy / sl * len;
            const QPointF a = toPx(map.taxels[i].x, map.taxels[i].y);
            const QPointF b = toPx(map.taxels[i].x + sx, map.taxels[i].y + sy);
            p->drawLine(a, b);
            const QPointF d = b - a;
            const double dl = std::sqrt(d.x() * d.x() + d.y() * d.y());
            if (dl > 4) {
                const QPointF u = d / dl, n(-u.y(), u.x());
                const double h = qMin(dl * 0.35, scale * 0.5);
                p->drawLine(b, b - u * h + n * h * 0.5);
                p->drawLine(b, b - u * h - n * h * 0.5);
            }
        }
    }
    if (m_index) {
        QFont f = p->font();
        f.setPixelSize(qMax(8, int(scale * 0.8)));
        p->setFont(f);
        p->setPen(m_text);
        for (int i = 0; i < Taxels; ++i) {
            const QPointF a = toPx(map.taxels[i].x, map.taxels[i].y);
            p->drawText(QRectF(a.x() - 20, a.y() - scale * 1.7, 40, scale * 1.2), Qt::AlignCenter, QString::number(i));
        }
    }
    if (!has) {
        p->setPen(m_text);
        p->drawText(area, Qt::AlignCenter, tr("Chưa có dữ liệu điểm"));
    }
}

// no map file: the 52 values in data order, 13 x 4
void TaxelView::paintGrid(QPainter *p, const QVector<double> &v, bool has, double denom)
{
    const QRectF area = boundingRect().adjusted(6, 24, -58, -6);
    const int cols = 13, rows = 4;
    const double cw = area.width() / cols, ch = qMin(area.height() / rows, cw * 1.4);
    QFont f = p->font();
    f.setPixelSize(qMax(8, int(qMin(cw, ch) * 0.3)));
    p->setFont(f);
    for (int i = 0; i < Taxels; ++i) {
        const QRectF r(area.left() + (i % cols) * cw + 1, area.top() + (i / cols) * ch + 1, cw - 2, ch - 2);
        const double fz = has ? v[3 * i + 2] : 0;
        p->setPen(Qt::NoPen);
        p->setBrush(fz <= 0 ? zeroColor() : scaleColor(fz / denom));
        p->drawRoundedRect(r, 3, 3);
        p->setPen(QColor(0, 0, 0, 180));
        p->drawText(r, Qt::AlignCenter, has ? QString::number(int(fz)) : QString::number(i));
    }
    p->setPen(m_text);
    p->drawText(boundingRect().adjusted(8, 4, -8, 0), Qt::AlignLeft | Qt::AlignTop,
                tr("Không có file bản đồ điểm: hiện Fz theo thứ tự idx 0..51"));
}

void TaxelView::paintLegend(QPainter *p, const QRectF &r, double denom)
{
    QLinearGradient g(r.bottomLeft(), r.topLeft());
    for (int i = 0; i <= 20; ++i)
        g.setColorAt(i / 20.0, scaleColor(i / 20.0));
    p->setPen(Qt::NoPen);
    p->setBrush(g);
    p->drawRect(r);
    QFont f = p->font();
    f.setPixelSize(10);
    p->setFont(f);
    p->setPen(m_text);
    p->drawText(QRectF(r.right() + 3, r.top() - 6, 40, 12), Qt::AlignLeft | Qt::AlignVCenter, QString::number(qRound(denom)));
    p->drawText(QRectF(r.right() + 3, r.bottom() - 6, 40, 12), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("0"));
}

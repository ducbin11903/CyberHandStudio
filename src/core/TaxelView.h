#pragma once

#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>

class TactileModel;

// One DP-S2015 pad seen from above, like the vendor's PXSR viewer: the 52 taxels and the points
// interpolated between them coloured by Fz, arrows for the shear force (Fx, Fy) of each taxel.
class TaxelView : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(TactileModel *model READ model WRITE setModel NOTIFY modelChanged)
    // 0 = colour scale from the largest Fz of the frame, 1 = fixed 0..255
    Q_PROPERTY(int scaleMode READ scaleMode WRITE setScaleMode NOTIFY styleChanged)
    Q_PROPERTY(bool showArrows READ showArrows WRITE setShowArrows NOTIFY styleChanged)
    Q_PROPERTY(bool showIndex READ showIndex WRITE setShowIndex NOTIFY styleChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY styleChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY styleChanged)

public:
    explicit TaxelView(QQuickItem *parent = nullptr);

    TactileModel *model() const { return m_model; }
    void setModel(TactileModel *m);
    int scaleMode() const { return m_scaleMode; }
    void setScaleMode(int m);
    bool showArrows() const { return m_arrows; }
    void setShowArrows(bool on);
    bool showIndex() const { return m_index; }
    void setShowIndex(bool on);
    QColor backgroundColor() const { return m_bg; }
    void setBackgroundColor(const QColor &c);
    QColor textColor() const { return m_text; }
    void setTextColor(const QColor &c);

    void paint(QPainter *p) override;

signals:
    void modelChanged();
    void styleChanged();

private:
    void paintGrid(QPainter *p, const QVector<double> &v, bool has, double denom);
    void paintLegend(QPainter *p, const QRectF &r, double denom);

    QPointer<TactileModel> m_model;
    int m_scaleMode = 0;
    bool m_arrows = true;
    bool m_index = false;
    QColor m_bg = QColor(0x21, 0x21, 0x21);
    QColor m_text = QColor(0xE0, 0xE0, 0xE0);
};

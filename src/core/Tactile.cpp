#include "Tactile.h"

#include "LiveSeries.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace Tactile {

bool parsePxs(const QString &line, Pxs *out)
{
    if (!line.startsWith(QLatin1String("PXS,")))
        return false;
    const QStringList f = line.trimmed().split(QLatin1Char(','));
    if (f.size() < 2 || f[1].isEmpty())
        return false;
    Pxs s;
    s.state = f[1].trimmed().toLower();
    s.seen = f.value(2).toInt();
    s.zero = f.value(3).toInt();
    s.spiKhz = f.value(4).toInt();
    s.powerOk = f.size() < 6 || f[5].trimmed() != QLatin1String("0");
    *out = s;
    return true;
}

bool parsePxf(const QString &line, Pxf *out)
{
    if (!line.startsWith(QLatin1String("PXF,")))
        return false;
    const QStringList f = line.trimmed().split(QLatin1Char(','));
    if (f.size() < 5 + 3 * Sensors)
        return false;
    Pxf p;
    bool ok = false;
    p.ms = f[1].toLongLong(&ok);
    if (!ok)
        return false;
    p.seq = f[2].toInt(&ok);
    if (!ok)
        return false;
    p.ok = f[3].toInt();
    p.zero = f[4].toInt();
    for (int i = 0; i < Sensors; ++i) {
        const int b = 5 + 3 * i;
        if (f[b].isEmpty() || f[b + 1].isEmpty() || f[b + 2].isEmpty())
            continue;
        bool a = false, c = false, d = false;
        const int fx = f[b].toInt(&a), fy = f[b + 1].toInt(&c), fz = f[b + 2].toInt(&d);
        if (!(a && c && d))
            continue;
        p.has[i] = true;
        p.f[i][0] = fx / 10.0;
        p.f[i][1] = fy / 10.0;
        p.f[i][2] = fz / 10.0;
    }
    *out = p;
    return true;
}

bool parsePxt(const QString &line, Pxt *out)
{
    const bool xyz = line.startsWith(QLatin1String("PXT3,"));
    if (!xyz && !line.startsWith(QLatin1String("PXT,")))
        return false;
    const QStringList f = line.trimmed().split(QLatin1Char(','));
    const int n = xyz ? 3 * Taxels : Taxels;
    if (f.size() < 3 + n)
        return false;
    Pxt t;
    t.xyz = xyz;
    bool ok = false;
    t.code = f[1].toInt(&ok);
    if (!ok || t.code < 1 || t.code > Sensors)
        return false;
    t.ms = f[2].toLongLong();
    t.v.resize(n);
    for (int i = 0; i < n; ++i) {
        t.v[i] = f[3 + i].toInt(&ok);
        if (!ok)
            return false;
    }
    *out = t;
    return true;
}

static const QColor kStops[10] = {QColor(0x00FF00), QColor(0x7FFF00), QColor(0xFFD700), QColor(0xFFA500),
                                  QColor(0xFF7F00), QColor(0xFF7256), QColor(0xFF6347), QColor(0xFF4500),
                                  QColor(0xEE0000), QColor(0xCD0000)};

QColor scaleColor(double t)
{
    const int level = qBound(0, int(std::floor(qBound(0.0, t, 1.0) * 255.0)), 255);
    const double p = level / 255.0 * 9.0;
    const int i = qMin(8, int(p));
    const double u = p - i;
    const QColor &a = kStops[i], &b = kStops[i + 1];
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * u), float(a.greenF() + (b.greenF() - a.greenF()) * u),
                            float(a.blueF() + (b.blueF() - a.blueF()) * u));
}

QColor zeroColor()
{
    return QColor(0x449999);
}

static bool readVec(const QJsonValue &v, double *out, int n)
{
    const QJsonArray a = v.toArray();
    if (a.size() != n)
        return false;
    for (int i = 0; i < n; ++i)
        out[i] = a[i].toDouble();
    return true;
}

bool TaxelMap::load(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = QCoreApplication::translate("Tactile", "Không mở được %1").arg(path);
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (doc.isNull()) {
        *error = QCoreApplication::translate("Tactile", "%1: JSON lỗi (%2)").arg(QFileInfo(path).fileName(), pe.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    const QJsonArray ta = root.value(QStringLiteral("taxels")).toArray();
    QVector<Taxel> taxels(Taxels);
    QVector<bool> got(Taxels, false);
    for (const QJsonValue &v : ta) {
        const QJsonObject o = v.toObject();
        const int idx = o.value(QStringLiteral("idx")).toInt(-1);
        if (idx < 0 || idx >= Taxels)
            continue;
        double pos[3];
        Taxel t;
        if (!readVec(o.value(QStringLiteral("pos")), pos, 3) || !readVec(o.value(QStringLiteral("R")), t.R, 9))
            continue;
        t.x = pos[0];
        t.y = pos[1];
        t.z = pos[2];
        taxels[idx] = t;
        got[idx] = true;
    }
    if (got.count(true) != Taxels) {
        *error = QCoreApplication::translate("Tactile", "%1: cần đủ 52 điểm (idx 0..51, pos, R), có %2")
                     .arg(QFileInfo(path).fileName()).arg(got.count(true));
        return false;
    }
    QVector<Interp> interp;
    for (const QJsonValue &v : root.value(QStringLiteral("interp")).toArray()) {
        const QJsonObject o = v.toObject();
        QJsonValue nv = o.value(QStringLiteral("neighbor"));
        if (nv.isUndefined())
            nv = o.value(QStringLiteral("neighbors"));
        QJsonValue wv = o.value(QStringLiteral("w"));
        if (wv.isUndefined())
            wv = o.value(QStringLiteral("weights"));
        double nn[4], ww[4];
        if (!readVec(nv, nn, 4) || !readVec(wv, ww, 4))
            continue;
        Interp p;
        bool okIdx = true;
        for (int k = 0; k < 4; ++k) {
            p.n[k] = int(nn[k]);
            p.w[k] = ww[k];
            okIdx = okIdx && p.n[k] >= 0 && p.n[k] < Taxels;
        }
        if (!okIdx)
            continue;
        double pos[3];
        if (readVec(o.value(QStringLiteral("pos")), pos, 3)) {
            p.x = pos[0];
            p.y = pos[1];
            p.z = pos[2];
        } else {
            // no position in the file: weighted position of the neighbours
            for (int k = 0; k < 4; ++k) {
                p.x += p.w[k] * taxels[p.n[k]].x;
                p.y += p.w[k] * taxels[p.n[k]].y;
                p.z += p.w[k] * taxels[p.n[k]].z;
            }
        }
        interp << p;
    }
    this->taxels = taxels;
    this->interp = interp;
    interpFromFile = !interp.isEmpty();
    if (!interpFromFile)
        generateInterp();
    return true;
}

static double cross(const QPointF &o, const QPointF &a, const QPointF &b)
{
    return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x());
}

void TaxelMap::generateInterp(double step)
{
    interp.clear();
    interpFromFile = false;
    if (!valid())
        return;
    // convex hull of the taxels (x, y): only points inside the pad are drawn
    QVector<QPointF> pts;
    for (const Taxel &t : taxels)
        pts << QPointF(t.x, t.y);
    std::sort(pts.begin(), pts.end(), [](const QPointF &a, const QPointF &b) {
        return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y());
    });
    QVector<QPointF> hull;
    for (int pass = 0; pass < 2; ++pass) {
        const int start = hull.size();
        for (int i = 0; i < pts.size(); ++i) {
            const QPointF &p = pass ? pts[pts.size() - 1 - i] : pts[i];
            while (hull.size() >= start + 2 && cross(hull[hull.size() - 2], hull.last(), p) <= 0)
                hull.removeLast();
            hull << p;
        }
        hull.removeLast();
    }
    auto inside = [&hull](double x, double y) {
        for (int i = 0; i < hull.size(); ++i)
            if (cross(hull[i], hull[(i + 1) % hull.size()], QPointF(x, y)) < -1e-9)
                return false;
        return true;
    };
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (const Taxel &t : taxels) {
        x0 = qMin(x0, t.x);
        x1 = qMax(x1, t.x);
        y0 = qMin(y0, t.y);
        y1 = qMax(y1, t.y);
    }
    for (double y = y0; y <= y1 + 1e-9; y += step) {
        for (double x = x0; x <= x1 + 1e-9; x += step) {
            if (!inside(x, y))
                continue;
            // 4 nearest taxels in the plane, inverse-distance weights
            int best[4] = {-1, -1, -1, -1};
            double bd[4] = {1e18, 1e18, 1e18, 1e18};
            for (int i = 0; i < taxels.size(); ++i) {
                const double d = (taxels[i].x - x) * (taxels[i].x - x) + (taxels[i].y - y) * (taxels[i].y - y);
                for (int k = 0; k < 4; ++k) {
                    if (d < bd[k]) {
                        for (int m = 3; m > k; --m) {
                            bd[m] = bd[m - 1];
                            best[m] = best[m - 1];
                        }
                        bd[k] = d;
                        best[k] = i;
                        break;
                    }
                }
            }
            if (bd[0] < 0.04 || bd[0] > 2.4 * 2.4) // on a taxel (drawn itself) or outside the sensing area
                continue;
            Interp p;
            p.x = x;
            p.y = y;
            double sum = 0;
            for (int k = 0; k < 4; ++k) {
                p.n[k] = best[k];
                p.w[k] = 1.0 / bd[k];
                sum += p.w[k];
            }
            for (int k = 0; k < 4; ++k) {
                p.w[k] /= sum;
                p.z += p.w[k] * taxels[p.n[k]].z;
            }
            interp << p;
        }
    }
}

} // namespace Tactile

using namespace Tactile;

TactileModel::TactileModel(QObject *parent)
    : QObject(parent)
    , m_series(new LiveSeries(this))
{
    m_fingers = {QStringLiteral("T"), QStringLiteral("I"), QStringLiteral("M"), QStringLiteral("R"), QStringLiteral("P"), QString()};
    m_series->setCapacity(3000);
    m_clock.start();
    m_readyClock.start();
    m_tick.setInterval(100);
    connect(&m_tick, &QTimer::timeout, this, &TactileModel::tick);
    m_tick.start();
}

QString TactileModel::stateText() const
{
    if (!m_available)
        return tr("Chưa kết nối MainBoard");
    if (m_state == QLatin1String("off"))
        return tr("Tắt");
    if (m_state == QLatin1String("pre"))
        return tr("Chuẩn bị (CS = 111)");
    if (m_state == QLatin1String("pwr"))
        return tr("Đã cấp nguồn");
    if (m_state == QLatin1String("hold"))
        return tr("Chờ cảm biến khởi động");
    if (m_state == QLatin1String("ready"))
        return tr("Sẵn sàng");
    if (m_state.isEmpty())
        return tr("Chưa rõ");
    return m_state;
}

double TactileModel::readyIn() const
{
    if (m_readyMs < 0)
        return -1;
    return qMax(0.0, (m_readyMs - m_readyClock.elapsed()) / 1000.0);
}

QVariantList TactileModel::sensors() const
{
    QVariantList out;
    for (int i = 0; i < Sensors; ++i) {
        const Sensor &s = m_s[i];
        out << QVariantMap{{QStringLiteral("code"), i + 1},
                           {QStringLiteral("present"), bool(m_seen & (1 << i))},
                           {QStringLiteral("ok"), s.ok},
                           {QStringLiteral("zeroed"), bool(m_zero & (1 << i))},
                           {QStringLiteral("fx"), s.f[0]},
                           {QStringLiteral("fy"), s.f[1]},
                           {QStringLiteral("fz"), s.f[2]},
                           {QStringLiteral("finger"), m_fingers.value(i)}};
    }
    return out;
}

bool TactileModel::force(int code, double *fx, double *fy, double *fz) const
{
    if (code < 1 || code > Sensors || !m_s[code - 1].ok)
        return false;
    *fx = m_s[code - 1].f[0];
    *fy = m_s[code - 1].f[1];
    *fz = m_s[code - 1].f[2];
    return true;
}

bool TactileModel::send(const QString &cmd)
{
    if (!m_available || !m_send) {
        emit message(tr("Tactile: chưa kết nối tới MainBoard (USB, WiFi hoặc CAN qua MainBoard)"), true);
        return false;
    }
    return m_send(cmd);
}

bool TactileModel::handleLine(const QString &raw)
{
    if (!raw.startsWith(QLatin1String("PX")) && !raw.startsWith(QLatin1String("OK px")) && !raw.startsWith(QLatin1String("TACT:")))
        return false;
    const QString line = raw.trimmed();
    if (line.startsWith(QLatin1String("PXF,"))) {
        Pxf f;
        if (parsePxf(line, &f))
            applyPxf(f);
        return !m_showLines;
    }
    if (line.startsWith(QLatin1String("PXT,")) || line.startsWith(QLatin1String("PXT3,"))) {
        Pxt t;
        if (parsePxt(line, &t))
            applyPxt(t);
        return !m_showLines;
    }
    if (line.startsWith(QLatin1String("PXS,"))) {
        Pxs s;
        if (parsePxs(line, &s))
            applyPxs(s);
        return false;
    }
    if (line.startsWith(QLatin1String("OK px on"))) {
        static const QRegularExpression reMs(QStringLiteral("(\\d+)\\s*ms"));
        const auto m = reMs.match(line);
        m_readyMs = m_readyClock.elapsed() + (m.hasMatch() ? m.captured(1).toLongLong() : 9000);
        m_readyQueried = false;
        m_state = QStringLiteral("pre");
        emit statusChanged();
        emit countdownChanged();
    } else if (line.startsWith(QLatin1String("OK px da on"))) {
        query();
    } else if (line.startsWith(QLatin1String("OK px off"))) {
        m_state = QStringLiteral("off");
        m_seen = m_zero = 0;
        m_readyMs = -1;
        m_streamSent = false;
        for (Sensor &s : m_s)
            s = Sensor();
        if (m_detail) {
            m_detail = false;
            emit detailChanged();
        }
        emit statusChanged();
        emit countdownChanged();
        emit forcesChanged();
        updateFingerColors();
    } else if (line.startsWith(QLatin1String("OK px zero"))) {
        query();
    }
    return false;
}

void TactileModel::applyPxs(const Pxs &s)
{
    const QString before = m_state;
    const bool zeroBefore = needZero();
    m_state = s.state;
    m_seen = s.seen & 0x3F;
    m_zero = s.zero & 0x3F;
    m_spiKhz = s.spiKhz;
    m_powerOk = s.powerOk;
    if (m_state == QLatin1String("ready")) {
        m_readyMs = -1;
        if (m_streamHz > 0 && !m_streamSent) {
            send(QStringLiteral("px stream %1").arg(m_streamHz));
            m_streamSent = true;
        }
        if (m_detail && before != QLatin1String("ready"))
            startTax();
    } else if (m_state == QLatin1String("off")) {
        // px off stops every stream; pre / pwr / hold keep it (it starts again once ready)
        m_streamSent = false;
        m_readyMs = -1;
    }
    if (!m_powerOk)
        emit message(tr("Tactile: TPS2553 báo quá dòng nguồn cảm biến (FAULT)"), true);
    if (needZero() && !zeroBefore)
        emit message(tr("Tactile: có cảm biến chưa zero. Thả tay (không chạm vật) rồi bấm Zero."), false);
    emit statusChanged();
    emit countdownChanged();
}

void TactileModel::applyPxf(const Pxf &f)
{
    const qint64 now = m_clock.elapsed();
    if (m_lastSeq >= 0) {
        const int gap = f.seq - m_lastSeq;
        if (gap > 1 && gap < 1000)
            m_pxfLost += gap - 1;
    }
    m_lastSeq = f.seq;
    ++m_pxfCount;
    ++m_pxfWindow;
    if ((f.zero & 0x3F) != m_zero) {
        m_zero = f.zero & 0x3F;
        emit statusChanged();
    }
    QStringList names;
    QVector<double> values;
    for (int i = 0; i < Sensors; ++i) {
        Sensor &s = m_s[i];
        s.ok = f.has[i];
        if (!s.ok)
            continue;
        for (int k = 0; k < 3; ++k)
            s.f[k] = f.f[i][k];
        s.at = now;
        const QString p = QStringLiteral("S%1 ").arg(i + 1);
        names << p + QStringLiteral("Fx") << p + QStringLiteral("Fy") << p + QStringLiteral("Fz");
        values << s.f[0] << s.f[1] << s.f[2];
    }
    if (!names.isEmpty())
        m_series->addSample(now / 1000.0, names, values);
    if (m_lastForcesEmit < 0 || now - m_lastForcesEmit >= 33) {
        m_lastForcesEmit = now;
        emit forcesChanged();
    }
}

void TactileModel::applyPxt(const Pxt &t)
{
    m_taxCode = t.code;
    m_taxXyz = t.xyz;
    m_tax.resize(3 * Taxels);
    for (int i = 0; i < Taxels; ++i) {
        if (t.xyz) {
            m_tax[3 * i] = t.v[3 * i];
            m_tax[3 * i + 1] = t.v[3 * i + 1];
            m_tax[3 * i + 2] = t.v[3 * i + 2];
        } else {
            m_tax[3 * i] = 0;
            m_tax[3 * i + 1] = 0;
            m_tax[3 * i + 2] = t.v[i];
        }
    }
    ++m_taxWindow;
    emit taxelsChanged();
}

void TactileModel::tick()
{
    const qint64 now = m_clock.elapsed();
    if (++m_ticks % 10 == 0) {
        m_pxfRate = m_pxfWindow;
        m_taxRate = m_taxWindow;
        m_pxfWindow = m_taxWindow = 0;
        emit statsChanged();
    }
    // sensors without a reading for 1 s are stale
    bool changed = false;
    for (Sensor &s : m_s) {
        if (s.ok && (s.at < 0 || now - s.at > 1000)) {
            s.ok = false;
            changed = true;
        }
    }
    if (changed || (m_lastForcesEmit >= 0 && now - m_lastForcesEmit >= 33 && m_pxfWindow > 0)) {
        m_lastForcesEmit = now;
        emit forcesChanged();
    }
    if (m_readyMs >= 0) {
        emit countdownChanged();
        const qint64 late = m_readyClock.elapsed() - m_readyMs;
        if (late > 3000 && !m_readyQueried) {
            m_readyQueried = true;
            query();
        } else if (late > 6000) {
            m_readyMs = -1;
            emit message(tr("Tactile: chưa ready sau %1 s (px st để xem trạng thái)").arg(qRound(late / 1000.0) + 9), true);
            emit countdownChanged();
        }
    }
    updateFingerColors();
}

void TactileModel::updateFingerColors()
{
    QVariantMap c;
    QHash<QString, double> best;
    for (int i = 0; i < Sensors; ++i) {
        const QString finger = m_fingers.value(i);
        if (finger.isEmpty() || !m_s[i].ok || !m_available)
            continue;
        const double fz = m_s[i].f[2];
        if (fz < 0.3 || fz <= best.value(finger, -1))
            continue;
        best[finger] = fz;
        c[finger] = scaleColor(fz / qMax(0.5, m_tipMaxN));
    }
    if (c != m_fingerColors) {
        m_fingerColors = c;
        emit fingerColorsChanged();
    }
}

void TactileModel::resetData()
{
    m_state.clear();
    m_seen = m_zero = m_spiKhz = 0;
    m_powerOk = true;
    m_streamSent = false;
    m_readyMs = -1;
    for (Sensor &s : m_s)
        s = Sensor();
    m_lastSeq = -1;
    m_pxfCount = m_pxfLost = m_pxfWindow = m_taxWindow = 0;
    m_pxfRate = m_taxRate = 0;
    m_taxCode = 0;
    m_tax.clear();
    m_series->clear();
    emit statusChanged();
    emit countdownChanged();
    emit forcesChanged();
    emit statsChanged();
    emit taxelsChanged();
    updateFingerColors();
}

void TactileModel::setAvailable(bool on, bool wifi)
{
    if (on == m_available && wifi == m_wifi)
        return;
    const bool was = m_available;
    m_available = on;
    m_wifi = wifi;
    if (on != was) {
        if (m_detail) {
            m_detail = false;
            emit detailChanged();
        }
        resetData();
        if (on)
            query();
    }
    emit availableChanged();
}

void TactileModel::stopStreams()
{
    if (!m_available)
        return;
    if (m_streamSent || m_pxfCount > 0)
        send(QStringLiteral("px stream 0"));
    if (m_detail || m_taxCode > 0)
        send(QStringLiteral("px tax 0"));
    m_streamSent = false;
    if (m_detail) {
        m_detail = false;
        emit detailChanged();
    }
}

void TactileModel::powerOn()
{
    if (!send(QStringLiteral("px on")))
        return;
    if (m_streamHz > 0) {
        send(QStringLiteral("px stream %1").arg(m_streamHz)); // starts by itself once ready
        m_streamSent = true;
    }
}

void TactileModel::zero()
{
    send(QStringLiteral("px zero"));
}

void TactileModel::powerOff()
{
    if (m_detail) {
        m_detail = false;
        emit detailChanged();
    }
    send(QStringLiteral("px off"));
    m_streamSent = false;
}

void TactileModel::query()
{
    send(QStringLiteral("px st"));
}

void TactileModel::startTax()
{
    send(QStringLiteral("px tax %1 %2%3").arg(m_selected).arg(effectiveTaxHz()).arg(m_xyz ? QStringLiteral(" xyz") : QString()));
}

void TactileModel::setSelected(int code)
{
    code = qBound(1, code, Sensors);
    if (code == m_selected)
        return;
    m_selected = code;
    if (m_detail)
        startTax();
    emit selectedChanged();
}

void TactileModel::setDetail(bool on)
{
    if (on == m_detail)
        return;
    if (on) {
        if (!m_available) {
            send(QString()); // reports "not connected"
            return;
        }
        m_detail = true;
        startTax();
    } else {
        m_detail = false;
        if (m_available)
            send(QStringLiteral("px tax 0"));
    }
    emit detailChanged();
}

void TactileModel::setStreamHz(int hz)
{
    hz = qBound(0, hz, 83);
    if (hz == m_streamHz)
        return;
    m_streamHz = hz;
    if (m_available && m_state == QLatin1String("ready")) {
        send(QStringLiteral("px stream %1").arg(hz));
        m_streamSent = hz > 0;
    }
    emit settingsChanged();
}

void TactileModel::setTaxHz(int hz)
{
    hz = qBound(1, hz, 83);
    if (hz == m_taxHz)
        return;
    m_taxHz = hz;
    if (m_detail)
        startTax();
    emit settingsChanged();
}

void TactileModel::setXyz(bool on)
{
    if (on == m_xyz)
        return;
    m_xyz = on;
    if (m_detail)
        startTax();
    emit settingsChanged();
}

void TactileModel::setFingers(const QStringList &f)
{
    QStringList v = f.mid(0, Sensors);
    while (v.size() < Sensors)
        v << QString();
    if (v == m_fingers)
        return;
    m_fingers = v;
    emit settingsChanged();
    emit forcesChanged();
    updateFingerColors();
}

void TactileModel::setFinger(int code, const QString &finger)
{
    if (code < 1 || code > Sensors)
        return;
    QStringList v = m_fingers;
    v[code - 1] = finger;
    setFingers(v);
}

void TactileModel::setTipMaxN(double n)
{
    n = qBound(0.5, n, 25.5);
    if (qFuzzyCompare(n, m_tipMaxN))
        return;
    m_tipMaxN = n;
    emit settingsChanged();
    updateFingerColors();
}

void TactileModel::setShowLines(bool on)
{
    if (on == m_showLines)
        return;
    m_showLines = on;
    emit settingsChanged();
}

QString TactileModel::mapInfo() const
{
    if (!m_map.valid())
        return m_mapError.isEmpty() ? tr("Chưa có file bản đồ điểm (DP-S2015_taxels52.json / DP-S2015_taxel_map.json)") : m_mapError;
    return tr("%1 · 52 điểm + %2 điểm nội suy (%3)")
        .arg(QFileInfo(m_mapPath).fileName())
        .arg(m_map.interp.size())
        .arg(m_map.interpFromFile ? tr("từ file") : tr("app tự tính"));
}

bool TactileModel::loadMap(const QString &pathOrUrl)
{
    QStringList candidates;
    if (!pathOrUrl.isEmpty()) {
        const QUrl u(pathOrUrl);
        candidates << (u.isLocalFile() ? u.toLocalFile() : pathOrUrl);
    } else {
        QSettings s;
        const QString saved = s.value(QStringLiteral("tactile/mapPath")).toString();
        if (!saved.isEmpty())
            candidates << saved;
        QStringList dirs{QCoreApplication::applicationDirPath(),
                         QCoreApplication::applicationDirPath() + QStringLiteral("/tactile"),
                         QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)};
        for (const QString &d : dirs)
            candidates << d + QStringLiteral("/DP-S2015_taxel_map.json") << d + QStringLiteral("/DP-S2015_taxels52.json");
    }
    QString lastError;
    for (const QString &p : candidates) {
        if (!QFileInfo::exists(p))
            continue;
        TaxelMap m;
        QString err;
        if (m.load(p, &err)) {
            m_map = m;
            m_mapPath = QDir::toNativeSeparators(p);
            m_mapError.clear();
            if (!pathOrUrl.isEmpty())
                QSettings().setValue(QStringLiteral("tactile/mapPath"), p);
            emit mapChanged();
            emit taxelsChanged();
            return true;
        }
        lastError = err;
    }
    if (!pathOrUrl.isEmpty()) {
        m_mapError = lastError.isEmpty() ? tr("Không thấy file %1").arg(candidates.value(0)) : lastError;
        emit message(m_mapError, true);
        emit mapChanged();
    }
    return false;
}

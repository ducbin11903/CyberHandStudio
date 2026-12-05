#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <functional>

class LiveSeries;

// PaXini DP-S2015 tactile sensors behind the MainBoard (fw mbtest-0.5, `px ...` commands).
// Lines: PXS (state), PXF (total force of the 6 sensors), PXT (Fz of 52 taxels), PXT3 (Fx, Fy, Fz of 52 taxels).
namespace Tactile {

constexpr int Sensors = 6;   // CS codes 1..6
constexpr int Taxels = 52;

struct Pxs {
    QString state;      // off, pre, pwr, hold, ready
    int seen = 0;       // bit (code - 1)
    int zero = 0;
    int spiKhz = 0;
    bool powerOk = true; // TPS2553 FAULT not active
};

struct Pxf {
    qint64 ms = 0;
    int seq = 0;
    int ok = 0;
    int zero = 0;
    bool has[Sensors] = {};
    double f[Sensors][3] = {}; // N: fx, fy, fz
};

struct Pxt {
    int code = 0;
    qint64 ms = 0;
    bool xyz = false;
    QVector<int> v; // xyz: 156 (fx, fy, fz per taxel), else 52 (fz)
};

bool parsePxs(const QString &line, Pxs *out);
bool parsePxf(const QString &line, Pxf *out);
bool parsePxt(const QString &line, Pxt *out); // PXT or PXT3

// PXSR colour scale: 10 stops spread over 0..1; 0 itself is the background colour
QColor scaleColor(double t);
QColor zeroColor();

// Position + frame of the 52 taxels of a pad, and the points drawn between them.
struct TaxelMap {
    struct Taxel {
        double x = 0, y = 0, z = 0;
        double R[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // col0 = R[0..2] (fx), col1 = R[3..5] (fy), col2 = R[6..8] (normal)
    };
    struct Interp {
        double x = 0, y = 0, z = 0;
        int n[4] = {0, 0, 0, 0};
        double w[4] = {0, 0, 0, 0};
    };
    QVector<Taxel> taxels;   // index = idx (data order)
    QVector<Interp> interp;  // from the file, or generated (IDW of the 4 nearest)
    bool interpFromFile = false;

    bool valid() const { return taxels.size() == Taxels; }
    // DP-S2015_taxels52.json ({"taxels":[{idx,pos,R}]}) or DP-S2015_taxel_map.json (+ "interp":[{neighbor,w,(pos)}])
    bool load(const QString &path, QString *error);
    void generateInterp(double stepMm = 0.5);
};

} // namespace Tactile

class TactileModel : public QObject
{
    Q_OBJECT
    // a MainBoard is on the current link (CAN bridge, WiFi, or USB with "ID: CyberHand-MB")
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QString state READ state NOTIFY statusChanged)
    Q_PROPERTY(QString stateText READ stateText NOTIFY statusChanged)
    Q_PROPERTY(int seen READ seen NOTIFY statusChanged)
    Q_PROPERTY(int zeroMask READ zeroMask NOTIFY statusChanged)
    Q_PROPERTY(bool powerFault READ powerFault NOTIFY statusChanged)
    Q_PROPERTY(int spiKhz READ spiKhz NOTIFY statusChanged)
    Q_PROPERTY(bool needZero READ needZero NOTIFY statusChanged)
    Q_PROPERTY(double readyIn READ readyIn NOTIFY countdownChanged)
    Q_PROPERTY(QVariantList sensors READ sensors NOTIFY forcesChanged)
    Q_PROPERTY(double pxfRate READ pxfRate NOTIFY statsChanged)
    Q_PROPERTY(int pxfLost READ pxfLost NOTIFY statsChanged)
    Q_PROPERTY(int pxfCount READ pxfCount NOTIFY statsChanged)
    Q_PROPERTY(double taxRate READ taxRate NOTIFY statsChanged)
    Q_PROPERTY(bool overWifi READ overWifi NOTIFY availableChanged)

    Q_PROPERTY(int selected READ selected WRITE setSelected NOTIFY selectedChanged)
    Q_PROPERTY(bool detail READ detail WRITE setDetail NOTIFY detailChanged)
    Q_PROPERTY(int taxCode READ taxCode NOTIFY taxelsChanged)
    Q_PROPERTY(bool taxXyz READ taxXyzData NOTIFY taxelsChanged)

    Q_PROPERTY(int streamHz READ streamHz WRITE setStreamHz NOTIFY settingsChanged)
    Q_PROPERTY(int taxHz READ taxHz WRITE setTaxHz NOTIFY settingsChanged)
    Q_PROPERTY(bool xyz READ xyz WRITE setXyz NOTIFY settingsChanged)
    Q_PROPERTY(QStringList fingers READ fingers WRITE setFingers NOTIFY settingsChanged)
    Q_PROPERTY(double tipMaxN READ tipMaxN WRITE setTipMaxN NOTIFY settingsChanged)
    Q_PROPERTY(bool showLines READ showLines WRITE setShowLines NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap fingerColors READ fingerColors NOTIFY fingerColorsChanged)

    Q_PROPERTY(bool mapLoaded READ mapLoaded NOTIFY mapChanged)
    Q_PROPERTY(QString mapPath READ mapPath NOTIFY mapChanged)
    Q_PROPERTY(QString mapInfo READ mapInfo NOTIFY mapChanged)
    Q_PROPERTY(LiveSeries *series READ series CONSTANT)

public:
    explicit TactileModel(QObject *parent = nullptr);

    using Sender = std::function<bool(const QString &)>;
    void setSender(Sender s) { m_send = std::move(s); }

    // a line from the MainBoard; true = a stream line the console should not show (unless showLines)
    bool handleLine(const QString &line);
    // the link to the MainBoard came up / went down; wifi = UART of the WiFi module in the path
    void setAvailable(bool on, bool wifi);
    // before Disconnect: stop the streams this app started
    void stopStreams();

    bool available() const { return m_available; }
    QString state() const { return m_state; }
    QString stateText() const;
    int seen() const { return m_seen; }
    int zeroMask() const { return m_zero; }
    bool powerFault() const { return !m_powerOk; }
    int spiKhz() const { return m_spiKhz; }
    bool needZero() const { return m_state == QLatin1String("ready") && (m_seen & ~m_zero & 0x3F) != 0; }
    double readyIn() const;
    QVariantList sensors() const;
    double pxfRate() const { return m_pxfRate; }
    int pxfLost() const { return m_pxfLost; }
    int pxfCount() const { return m_pxfCount; }
    double taxRate() const { return m_taxRate; }
    bool overWifi() const { return m_wifi; }

    int selected() const { return m_selected; }
    void setSelected(int code);
    bool detail() const { return m_detail; }
    void setDetail(bool on);
    int taxCode() const { return m_taxCode; }
    bool taxXyzData() const { return m_taxXyz; }
    // latest taxels of taxCode(): 52 x (fx, fy, fz), raw units; fz-only data has fx = fy = 0
    const QVector<double> &taxelValues() const { return m_tax; }
    bool hasTaxels() const { return m_taxCode > 0; }

    int streamHz() const { return m_streamHz; }
    void setStreamHz(int hz);
    int taxHz() const { return m_taxHz; }
    void setTaxHz(int hz);
    int effectiveTaxHz() const { return m_wifi ? qMin(m_taxHz, 20) : m_taxHz; }
    bool xyz() const { return m_xyz; }
    void setXyz(bool on);
    QStringList fingers() const { return m_fingers; }
    void setFingers(const QStringList &f);
    Q_INVOKABLE void setFinger(int code, const QString &finger);
    double tipMaxN() const { return m_tipMaxN; }
    void setTipMaxN(double n);
    bool showLines() const { return m_showLines; }
    void setShowLines(bool on);
    QVariantMap fingerColors() const { return m_fingerColors; }

    bool mapLoaded() const { return m_map.valid(); }
    QString mapPath() const { return m_mapPath; }
    QString mapInfo() const;
    const Tactile::TaxelMap &map() const { return m_map; }
    LiveSeries *series() const { return m_series; }

    // current force of a sensor (N); false when it has no fresh data
    bool force(int code, double *fx, double *fy, double *fz) const;
    bool hasForceData() const { return m_pxfCount > 0; }

    Q_INVOKABLE void powerOn();
    Q_INVOKABLE void zero();
    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void query();
    // "" = look next to the exe / in the config folder
    Q_INVOKABLE bool loadMap(const QString &pathOrUrl = QString());
    Q_INVOKABLE QColor colorAt(double t) const { return Tactile::scaleColor(t); }

signals:
    void availableChanged();
    void statusChanged();
    void countdownChanged();
    void forcesChanged();
    void statsChanged();
    void selectedChanged();
    void detailChanged();
    void taxelsChanged();
    void settingsChanged();
    void fingerColorsChanged();
    void mapChanged();
    void message(const QString &text, bool error);

private:
    bool send(const QString &cmd);
    void applyPxs(const Tactile::Pxs &s);
    void applyPxf(const Tactile::Pxf &f);
    void applyPxt(const Tactile::Pxt &t);
    void startTax();
    void tick();
    void updateFingerColors();
    void resetData();

    Sender m_send;
    bool m_available = false;
    bool m_wifi = false;
    QString m_state;
    int m_seen = 0;
    int m_zero = 0;
    int m_spiKhz = 0;
    bool m_powerOk = true;
    bool m_streamSent = false;
    QElapsedTimer m_readyClock;
    qint64 m_readyMs = -1;      // expected ready time on m_readyClock, -1 = no countdown
    bool m_readyQueried = false;

    struct Sensor {
        bool ok = false;
        double f[3] = {0, 0, 0};
        qint64 at = -1;           // m_clock ms of the last OK reading
    };
    Sensor m_s[Tactile::Sensors];
    QElapsedTimer m_clock;
    int m_lastSeq = -1;
    int m_pxfCount = 0;
    int m_pxfLost = 0;
    int m_pxfWindow = 0;
    int m_taxWindow = 0;
    double m_pxfRate = 0;
    double m_taxRate = 0;
    qint64 m_lastForcesEmit = -1;

    int m_selected = 1;
    bool m_detail = false;
    int m_taxCode = 0;
    bool m_taxXyz = false;
    QVector<double> m_tax;

    int m_streamHz = 50;
    int m_taxHz = 20;
    bool m_xyz = true;
    QStringList m_fingers;
    double m_tipMaxN = 10.0;
    bool m_showLines = false;
    QVariantMap m_fingerColors;

    Tactile::TaxelMap m_map;
    QString m_mapPath;
    QString m_mapError;

    LiveSeries *m_series;
    QTimer m_tick;
    int m_ticks = 0;
};

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QHash>
#include <QMainWindow>
#include <QVariantMap>

extern "C" {
#include "environment_simulator.h"
}

class QComboBox;
class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSerialPort;
class QTimer;
class ProtocolDecoder;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void startDemoMode();

private slots:
    void refreshPorts();
    void toggleConnection();
    void readSerialData();
    void handleSerialError();
    void updateDeviceValues(const QVariantMap &values);
    void updateEnvironmentValues(const QVariantMap &values);
    void checkHeartbeat();
    void handleControlAck(quint8 functionCode, bool success);

private:
    QSerialPort *serial_;
    ProtocolDecoder *decoder_;
    QComboBox *portCombo_;
    QComboBox *baudCombo_;
    QPushButton *connectButton_;
    QLabel *connectionStatus_;
    QPlainTextEdit *operationLog_;
    QPlainTextEdit *faultLog_;
    QHash<QString, QLabel *> valueLabels_;
    QTimer *heartbeatTimer_;
    QTimer *ackTimer_;
    QCheckBox *backlightCheck_ = nullptr;
    QComboBox *brightnessCombo_ = nullptr;
    QCheckBox *buzzerCheck_ = nullptr;
    quint8 pendingFunction_ = 0;
    bool demoMode_ = false;
    qint64 lastFrameMs_ = 0;
    EnvironmentSimulator demoSimulator_{};
    quint32 demoDeviceSequence_ = 0;
    quint32 demoEnvironmentSequence_ = 0;
    int demoTick_ = 0;

    QWidget *createMainPage();
    QWidget *createDeviceGroup();
    QWidget *createEnvironmentGroup();
    QWidget *createControlGroup();
    QWidget *createLogPanel();
    void appendOperation(const QString &message);
    void appendFault(const QString &message);
    void setConnectionState(bool connected, const QString &detail);
    void sendValueCommand(quint8 functionCode, quint8 value);
    void sendTimeCommand();
    void sendCommand(const QByteArray &frame, quint8 functionCode);
    void sendDeviceAck();
    static QString functionName(quint8 functionCode);
    static QString stateText(int value);
    static QString availablePercent(int value);
};

#endif

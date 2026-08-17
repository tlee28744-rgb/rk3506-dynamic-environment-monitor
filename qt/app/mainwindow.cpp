#include "mainwindow.h"

#include "protocoldecoder.h"

extern "C" {
#include "frame_codec.h"
#include "command_codec.h"
}

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
constexpr int kUnavailable = 0xFF;

QLabel *makeValueLabel()
{
    auto *label = new QLabel(QStringLiteral("--"));
    label->setProperty("value", true);
    label->setMinimumWidth(110);
    return label;
}

void addLabeledValue(QGridLayout *layout, int row, int column,
                     const QString &caption, QLabel *value)
{
    auto *name = new QLabel(caption);
    name->setProperty("fieldName", true);
    layout->addWidget(name, row, column * 2);
    layout->addWidget(value, row, column * 2 + 1);
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      serial_(new QSerialPort(this)),
      decoder_(new ProtocolDecoder(this)),
      portCombo_(new QComboBox),
      baudCombo_(new QComboBox),
      connectButton_(new QPushButton(QStringLiteral("连接"))),
      connectionStatus_(new QLabel(QStringLiteral("设备串口离线"))),
      operationLog_(new QPlainTextEdit),
      faultLog_(new QPlainTextEdit),
      heartbeatTimer_(new QTimer(this)),
      ackTimer_(new QTimer(this))
{
    setWindowTitle(QStringLiteral("动态环境监控系统"));
    resize(1366, 850);

    auto *tabs = new QTabWidget;
    tabs->addTab(createMainPage(), QStringLiteral("主页面"));
    tabs->addTab(new QLabel(QStringLiteral("数据下载功能将在后续阶段实现")),
                 QStringLiteral("数据下载"));
    tabs->addTab(new QLabel(QStringLiteral("视频流显示功能将在后续阶段实现")),
                 QStringLiteral("视频流显示"));
    tabs->addTab(new QLabel(QStringLiteral("参数设置功能将在后续阶段实现")),
                 QStringLiteral("参数设置"));
    setCentralWidget(tabs);

    baudCombo_->addItems({QStringLiteral("115200"), QStringLiteral("9600")});
    operationLog_->setReadOnly(true);
    faultLog_->setReadOnly(true);
    operationLog_->document()->setMaximumBlockCount(1000);
    faultLog_->document()->setMaximumBlockCount(1000);

    connect(connectButton_, &QPushButton::clicked,
            this, &MainWindow::toggleConnection);
    connect(serial_, &QSerialPort::readyRead,
            this, &MainWindow::readSerialData);
    connect(serial_, &QSerialPort::errorOccurred,
            this, [this](QSerialPort::SerialPortError error) {
                if (error != QSerialPort::NoError) {
                    handleSerialError();
                }
            });
    connect(decoder_, &ProtocolDecoder::deviceFrameDecoded,
            this, &MainWindow::updateDeviceValues);
    connect(decoder_, &ProtocolDecoder::environmentFrameDecoded,
            this, &MainWindow::updateEnvironmentValues);
    connect(decoder_, &ProtocolDecoder::protocolWarning,
            this, &MainWindow::appendFault);
    connect(decoder_, &ProtocolDecoder::controlAckDecoded,
            this, &MainWindow::handleControlAck);
    connect(heartbeatTimer_, &QTimer::timeout,
            this, &MainWindow::checkHeartbeat);
    heartbeatTimer_->start(1000);
    ackTimer_->setSingleShot(true);
    ackTimer_->setInterval(1500);
    connect(ackTimer_, &QTimer::timeout, this, [this]() {
        appendFault(QStringLiteral("控制ACK超时：%1").arg(functionName(pendingFunction_)));
        pendingFunction_ = 0;
    });

    setStyleSheet(QStringLiteral(R"(
        QMainWindow, QWidget { background:#0b1d39; color:#d7e7ff; }
        QTabWidget::pane, QGroupBox { border:1px solid #2d69a1; border-radius:5px; }
        QTabBar::tab { background:#11294c; padding:10px 22px; }
        QTabBar::tab:selected { color:#52f5de; background:#15365e; }
        QGroupBox { margin-top:12px; padding-top:12px; color:#52f5de; }
        QLabel[fieldName="true"] { border:1px solid #214a75; padding:7px; }
        QLabel[value="true"] { border:1px solid #214a75; padding:7px; color:#58f5df; font-weight:bold; }
        QPushButton, QComboBox { background:#15365e; border:1px solid #315c8e; padding:6px; }
        QPushButton:disabled { color:#60748c; }
        QPlainTextEdit { background:#07182d; border:1px solid #214a75; color:#58f5df; }
    )"));

    refreshPorts();
    appendOperation(QStringLiteral("系统就绪，等待串口连接"));
}

MainWindow::~MainWindow()
{
    if (serial_->isOpen()) {
        serial_->close();
    }
}

void MainWindow::startDemoMode()
{
    demoMode_ = true;
    if (serial_->isOpen()) {
        serial_->close();
    }
    portCombo_->setEnabled(false);
    baudCombo_->setEnabled(false);
    connectButton_->setEnabled(false);
    connectionStatus_->setText(QStringLiteral("演示模式（模拟串口帧）"));
    connectionStatus_->setStyleSheet(QStringLiteral("color:#f6c85f"));
    appendOperation(QStringLiteral("已进入演示模式：环境数据为模拟值，不代表真实传感器"));
    environment_simulator_init(&demoSimulator_, 123456U);

    auto *timer = new QTimer(this);
    const auto emitDemoFrames = [this]() {
        const QDateTime now = QDateTime::currentDateTime();
        ProtocolDevicePayload device{};
        device.year = static_cast<uint16_t>(now.date().year());
        device.month = static_cast<uint8_t>(now.date().month());
        device.day = static_cast<uint8_t>(now.date().day());
        device.hour = static_cast<uint8_t>(now.time().hour());
        device.minute = static_cast<uint8_t>(now.time().minute());
        device.second = static_cast<uint8_t>(now.time().second());
        device.memory_free_percent = 72;
        device.cpu_usage_percent = static_cast<uint8_t>(10 + (demoTick_ % 15));
        device.disk_usage_percent = 38;
        device.heartbeat_interval_seconds = 2;
        device.key_5_state = PROTOCOL_UNAVAILABLE_U8;
        device.key_f_state = PROTOCOL_UNAVAILABLE_U8;
        device.battery_percent = 88;
        device.light_state = 1;
        device.backlight_enabled = 1;
        device.backlight_level = 5;
        device.buzzer_enabled = 0;
        uint8_t deviceFrame[PROTOCOL_LONG_FRAME_SIZE];
        protocol_encode_device_frame(++demoDeviceSequence_, &device,
                                     deviceFrame, sizeof(deviceFrame));
        decoder_->feed(QByteArray(reinterpret_cast<const char *>(deviceFrame),
                                  sizeof(deviceFrame)));

        if ((demoTick_ % 2) == 0) {
            environment_simulator_update(&demoSimulator_);
            const EnvironmentStatus *status = environment_simulator_status(&demoSimulator_);
            ProtocolEnvironmentPayload environment{};
            environment.temperature_deci_c = static_cast<int16_t>(status->temperature_c * 10.0 + 0.5);
            environment.humidity_deci_percent = static_cast<uint16_t>(status->humidity_percent * 10.0 + 0.5);
            environment.pressure_deci_hpa = static_cast<uint16_t>(status->pressure_hpa * 10.0 + 0.5);
            environment.altitude_deci_m = static_cast<int16_t>(status->altitude_m * 10.0 + 0.5);
            environment.oxygen_deci_percent = static_cast<uint16_t>(status->oxygen_percent * 10.0 + 0.5);
            environment.co2_ppm = static_cast<uint16_t>(status->co2_ppm + 0.5);
            environment.h2s_deci_ppm = static_cast<uint16_t>(status->h2s_ppm * 10.0 + 0.5);
            environment.ch4_deci_lel = static_cast<uint16_t>(status->ch4_lel * 10.0 + 0.5);
            environment.heading_deci_degree = static_cast<uint16_t>(status->heading_degree * 10.0 + 0.5);
            environment.x = status->x;
            environment.y = status->y;
            environment.compass_valid = static_cast<uint16_t>(status->compass_valid);
            environment.illumination_enabled = static_cast<uint8_t>(status->illumination_enabled);
            environment.alarm_red_enabled = static_cast<uint8_t>(status->alarm_red_enabled);
            environment.alarm_yellow_enabled = static_cast<uint8_t>(status->alarm_yellow_enabled);
            environment.alarm_green_enabled = static_cast<uint8_t>(status->alarm_green_enabled);
            environment.alarm_buzzer_enabled = static_cast<uint8_t>(status->alarm_buzzer_enabled);
            environment.touch_valid = static_cast<uint8_t>(status->touch_valid);
            environment.data_valid = static_cast<uint8_t>(status->data_valid);
            uint8_t environmentFrame[PROTOCOL_LONG_FRAME_SIZE];
            protocol_encode_environment_frame(++demoEnvironmentSequence_, &environment,
                                              environmentFrame, sizeof(environmentFrame));
            decoder_->feed(QByteArray(reinterpret_cast<const char *>(environmentFrame),
                                      sizeof(environmentFrame)));
        }
        ++demoTick_;
    };
    connect(timer, &QTimer::timeout, this, emitDemoFrames);
    emitDemoFrames();
    timer->start(500);
}

QWidget *MainWindow::createMainPage()
{
    auto *page = new QWidget;
    auto *pageLayout = new QVBoxLayout(page);

    auto *connection = new QHBoxLayout;
    auto *refresh = new QPushButton(QStringLiteral("刷新串口"));
    connection->addWidget(new QLabel(QStringLiteral("串口：")));
    connection->addWidget(portCombo_);
    connection->addWidget(new QLabel(QStringLiteral("波特率：")));
    connection->addWidget(baudCombo_);
    connection->addWidget(refresh);
    connection->addWidget(connectButton_);
    connection->addSpacing(20);
    connection->addWidget(connectionStatus_);
    connection->addStretch();
    pageLayout->addLayout(connection);
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshPorts);

    auto *content = new QHBoxLayout;
    auto *left = new QVBoxLayout;
    left->addWidget(createControlGroup());
    left->addWidget(createDeviceGroup());
    left->addWidget(createEnvironmentGroup());
    content->addLayout(left, 4);
    content->addWidget(createLogPanel(), 1);
    pageLayout->addLayout(content, 1);
    return page;
}

QWidget *MainWindow::createDeviceGroup()
{
    auto *group = new QGroupBox(QStringLiteral("设备监控"));
    auto *grid = new QGridLayout(group);
    const QList<QPair<QString, QString>> fields = {
        {"time", QStringLiteral("系统时间")},
        {"cpu", QStringLiteral("CPU利用率")},
        {"memory", QStringLiteral("内存使用量")},
        {"disk", QStringLiteral("磁盘容量")},
        {"heartbeat", QStringLiteral("心跳阈值")},
        {"key5", QStringLiteral("按键5状态")},
        {"keyf", QStringLiteral("按键F状态")},
        {"battery", QStringLiteral("电池余量")},
        {"light", QStringLiteral("灯光状态")},
        {"backlight", QStringLiteral("背光状态")},
        {"buzzer", QStringLiteral("蜂鸣器状态")},
        {"sequence", QStringLiteral("生命信号")},
    };
    for (qsizetype index = 0; index < fields.size(); ++index) {
        auto *value = makeValueLabel();
        valueLabels_.insert(fields[index].first, value);
        addLabeledValue(grid, static_cast<int>(index / 3),
                        static_cast<int>(index % 3), fields[index].second, value);
    }
    return group;
}

QWidget *MainWindow::createEnvironmentGroup()
{
    auto *group = new QGroupBox(QStringLiteral("环境监控（模拟数据）"));
    auto *grid = new QGridLayout(group);
    const QList<QPair<QString, QString>> fields = {
        {"temperature", QStringLiteral("温度")}, {"humidity", QStringLiteral("湿度")},
        {"pressure", QStringLiteral("大气压强")}, {"altitude", QStringLiteral("海拔高度")},
        {"oxygen", QStringLiteral("氧气浓度")}, {"co2", QStringLiteral("二氧化碳浓度")},
        {"h2s", QStringLiteral("硫化氢浓度")}, {"ch4", QStringLiteral("甲烷浓度")},
        {"x", QStringLiteral("X坐标")}, {"y", QStringLiteral("Y坐标")},
        {"heading", QStringLiteral("罗盘航向角")}, {"compass", QStringLiteral("罗盘状态")},
        {"illumination", QStringLiteral("照明灯状态")}, {"red", QStringLiteral("报警器红灯")},
        {"yellow", QStringLiteral("报警器黄灯")}, {"green", QStringLiteral("报警器绿灯")},
        {"alarm_buzzer", QStringLiteral("报警器蜂鸣器")},
        {"environment_sequence", QStringLiteral("环境生命信号")},
    };
    for (qsizetype index = 0; index < fields.size(); ++index) {
        auto *value = makeValueLabel();
        valueLabels_.insert(fields[index].first, value);
        addLabeledValue(grid, static_cast<int>(index / 3),
                        static_cast<int>(index % 3), fields[index].second, value);
    }
    return group;
}

QWidget *MainWindow::createControlGroup()
{
    auto *group = new QGroupBox(QStringLiteral("控制区域"));
    group->setMaximumHeight(125);
    auto *layout = new QGridLayout(group);
    backlightCheck_ = new QCheckBox(QStringLiteral("开启背光"));
    brightnessCombo_ = new QComboBox;
    brightnessCombo_->addItems({QStringLiteral("20%"), QStringLiteral("40%"),
                                QStringLiteral("60%"), QStringLiteral("80%"),
                                QStringLiteral("100%")});
    brightnessCombo_->setCurrentIndex(4);
    buzzerCheck_ = new QCheckBox(QStringLiteral("开启蜂鸣器"));
    auto *syncTime = new QPushButton(QStringLiteral("同步校时"));
    layout->addWidget(backlightCheck_, 0, 0, 1, 2);
    layout->addWidget(brightnessCombo_, 0, 2, 1, 2);
    layout->addWidget(buzzerCheck_, 0, 4, 1, 2);
    layout->addWidget(syncTime, 0, 6, 1, 2);
    connect(backlightCheck_, &QCheckBox::toggled, this, [this](bool checked) {
        sendValueCommand(PROTOCOL_FUNCTION_BACKLIGHT_ENABLE, checked ? 1 : 0);
    });
    connect(brightnessCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        sendValueCommand(PROTOCOL_FUNCTION_BACKLIGHT_LEVEL, static_cast<quint8>(index + 1));
    });
    connect(buzzerCheck_, &QCheckBox::toggled, this, [this](bool checked) {
        sendValueCommand(PROTOCOL_FUNCTION_BUZZER_ENABLE, checked ? 1 : 0);
    });
    connect(syncTime, &QPushButton::clicked, this, &MainWindow::sendTimeCommand);

    const QStringList labels = {
        QStringLiteral("站立释放"), QStringLiteral("卧倒释放"),
        QStringLiteral("立即停止"), QStringLiteral("站立锁定"),
        QStringLiteral("卧倒锁定"), QStringLiteral("前进"),
        QStringLiteral("后退"), QStringLiteral("左转"), QStringLiteral("右转")};
    for (qsizetype index = 0; index < labels.size(); ++index) {
        const QString &label = labels[index];
        auto *button = new QPushButton(label);
        button->setEnabled(false);
        button->setToolTip(QStringLiteral("现有协议未定义该功能，暂不下发"));
        layout->addWidget(button, 1, static_cast<int>(index));
    }
    return group;
}

void MainWindow::sendValueCommand(quint8 functionCode, quint8 value)
{
    ProtocolControlCommand command{};
    command.function_code = functionCode;
    command.value = value;
    uint8_t raw[PROTOCOL_CONTROL_FRAME_SIZE];
    const int size = protocol_encode_control_command(&command, raw, sizeof(raw));
    if (size > 0) sendCommand(QByteArray(reinterpret_cast<const char *>(raw), size), functionCode);
}

void MainWindow::sendTimeCommand()
{
    const QDateTime now = QDateTime::currentDateTime();
    ProtocolControlCommand command{};
    command.function_code = PROTOCOL_FUNCTION_SET_TIME;
    command.date_time.year = static_cast<uint16_t>(now.date().year());
    command.date_time.month = static_cast<uint8_t>(now.date().month());
    command.date_time.day = static_cast<uint8_t>(now.date().day());
    command.date_time.hour = static_cast<uint8_t>(now.time().hour());
    command.date_time.minute = static_cast<uint8_t>(now.time().minute());
    command.date_time.second = static_cast<uint8_t>(now.time().second());
    uint8_t raw[PROTOCOL_TIME_FRAME_SIZE];
    const int size = protocol_encode_control_command(&command, raw, sizeof(raw));
    if (size > 0) sendCommand(QByteArray(reinterpret_cast<const char *>(raw), size), command.function_code);
}

void MainWindow::sendCommand(const QByteArray &frame, quint8 functionCode)
{
    if (pendingFunction_ != 0) {
        appendFault(QStringLiteral("上一条控制指令仍在等待ACK"));
        return;
    }
    if (!demoMode_ && !serial_->isOpen()) {
        appendFault(QStringLiteral("串口未连接，无法下发%1").arg(functionName(functionCode)));
        return;
    }
    pendingFunction_ = functionCode;
    appendOperation(QStringLiteral("下发控制：%1").arg(functionName(functionCode)));
    if (demoMode_) {
        QTimer::singleShot(80, this, [this, functionCode]() { handleControlAck(functionCode, true); });
    } else if (serial_->write(frame) != frame.size()) {
        appendFault(QStringLiteral("控制帧写入失败：%1").arg(serial_->errorString()));
        pendingFunction_ = 0;
        return;
    }
    ackTimer_->start();
}

void MainWindow::handleControlAck(quint8 functionCode, bool success)
{
    if (pendingFunction_ == 0 || functionCode != pendingFunction_) {
        appendFault(QStringLiteral("收到非预期ACK：%1").arg(functionName(functionCode)));
        return;
    }
    ackTimer_->stop();
    pendingFunction_ = 0;
    if (success) appendOperation(QStringLiteral("控制执行成功：%1").arg(functionName(functionCode)));
    else appendFault(QStringLiteral("板端控制执行失败：%1").arg(functionName(functionCode)));
}

QString MainWindow::functionName(quint8 functionCode)
{
    switch (functionCode) {
    case PROTOCOL_FUNCTION_BACKLIGHT_ENABLE: return QStringLiteral("背光开关");
    case PROTOCOL_FUNCTION_BACKLIGHT_LEVEL: return QStringLiteral("背光亮度");
    case PROTOCOL_FUNCTION_BUZZER_ENABLE: return QStringLiteral("蜂鸣器开关");
    case PROTOCOL_FUNCTION_SET_TIME: return QStringLiteral("同步校时");
    default: return QStringLiteral("未知功能0x%1").arg(functionCode, 2, 16, QLatin1Char('0'));
    }
}

QWidget *MainWindow::createLogPanel()
{
    auto *panel = new QWidget;
    auto *layout = new QVBoxLayout(panel);
    auto *operationGroup = new QGroupBox(QStringLiteral("操作日志"));
    auto *operationLayout = new QVBoxLayout(operationGroup);
    operationLayout->addWidget(operationLog_);
    auto *faultGroup = new QGroupBox(QStringLiteral("故障日志"));
    auto *faultLayout = new QVBoxLayout(faultGroup);
    faultLayout->addWidget(faultLog_);
    layout->addWidget(operationGroup, 2);
    layout->addWidget(faultGroup, 1);
    return panel;
}

void MainWindow::refreshPorts()
{
    const QString current = portCombo_->currentData().toString();
    portCombo_->clear();
    for (const QSerialPortInfo &port : QSerialPortInfo::availablePorts()) {
        portCombo_->addItem(QStringLiteral("%1 - %2").arg(port.portName(), port.description()),
                            port.systemLocation());
    }
    const int previous = portCombo_->findData(current);
    if (previous >= 0) {
        portCombo_->setCurrentIndex(previous);
    }
}

void MainWindow::toggleConnection()
{
    if (serial_->isOpen()) {
        serial_->close();
        setConnectionState(false, QStringLiteral("已主动断开"));
        appendOperation(QStringLiteral("串口已断开"));
        return;
    }
    if (portCombo_->currentIndex() < 0) {
        appendFault(QStringLiteral("未找到可用串口"));
        return;
    }
    serial_->setPortName(portCombo_->currentData().toString());
    serial_->setBaudRate(baudCombo_->currentText().toInt());
    serial_->setDataBits(QSerialPort::Data8);
    serial_->setParity(QSerialPort::NoParity);
    serial_->setStopBits(QSerialPort::OneStop);
    serial_->setFlowControl(QSerialPort::NoFlowControl);
    if (!serial_->open(QIODevice::ReadWrite)) {
        appendFault(QStringLiteral("串口打开失败：%1").arg(serial_->errorString()));
        return;
    }
    setConnectionState(true, QStringLiteral("串口已连接，等待状态帧"));
    appendOperation(QStringLiteral("串口连接成功：%1 @ %2")
                        .arg(serial_->portName()).arg(serial_->baudRate()));
}

void MainWindow::readSerialData()
{
    decoder_->feed(serial_->readAll());
}

void MainWindow::handleSerialError()
{
    if (!serial_->isOpen()) {
        return;
    }
    const auto error = serial_->error();
    if (error == QSerialPort::ResourceError || error == QSerialPort::DeviceNotFoundError ||
        error == QSerialPort::PermissionError) {
        appendFault(QStringLiteral("串口异常断开：%1").arg(serial_->errorString()));
        serial_->close();
        setConnectionState(false, QStringLiteral("串口异常断开"));
    }
}

void MainWindow::updateDeviceValues(const QVariantMap &values)
{
    lastFrameMs_ = QDateTime::currentMSecsSinceEpoch();
    setConnectionState(true, QStringLiteral("设备串口在线（心跳正常）"));
    valueLabels_["time"]->setText(values["time"].toString());
    valueLabels_["cpu"]->setText(QStringLiteral("%1%").arg(values["cpu"].toInt()));
    valueLabels_["memory"]->setText(QStringLiteral("%1%").arg(100 - values["memory_free"].toInt()));
    valueLabels_["disk"]->setText(QStringLiteral("%1%").arg(values["disk"].toInt()));
    valueLabels_["heartbeat"]->setText(QStringLiteral("%1秒").arg(values["heartbeat"].toInt()));
    valueLabels_["key5"]->setText(stateText(values["key5"].toInt()));
    valueLabels_["keyf"]->setText(stateText(values["keyf"].toInt()));
    valueLabels_["battery"]->setText(availablePercent(values["battery"].toInt()));
    valueLabels_["light"]->setText(stateText(values["light"].toInt()));
    valueLabels_["backlight"]->setText(stateText(values["backlight"].toInt()));
    valueLabels_["buzzer"]->setText(stateText(values["buzzer"].toInt()));
    valueLabels_["sequence"]->setText(values["sequence"].toString());
    sendDeviceAck();
}

void MainWindow::sendDeviceAck()
{
    if (demoMode_ || !serial_->isOpen()) return;
    const ProtocolControlAck ack = {PROTOCOL_DEVICE_FRAME_ID, 1};
    uint8_t raw[PROTOCOL_ACK_FRAME_SIZE];
    const int size = protocol_encode_control_ack(&ack, raw, sizeof(raw));
    if (size <= 0 || serial_->write(reinterpret_cast<const char *>(raw), size) != size) {
        appendFault(QStringLiteral("设备状态ACK发送失败：%1").arg(serial_->errorString()));
    }
}

void MainWindow::updateEnvironmentValues(const QVariantMap &values)
{
    lastFrameMs_ = QDateTime::currentMSecsSinceEpoch();
    valueLabels_["temperature"]->setText(QStringLiteral("%1 ℃").arg(values["temperature"].toDouble(), 0, 'f', 1));
    valueLabels_["humidity"]->setText(QStringLiteral("%1 %RH").arg(values["humidity"].toDouble(), 0, 'f', 1));
    valueLabels_["pressure"]->setText(QStringLiteral("%1 hPa").arg(values["pressure"].toDouble(), 0, 'f', 1));
    valueLabels_["altitude"]->setText(QStringLiteral("%1 m").arg(values["altitude"].toDouble(), 0, 'f', 1));
    valueLabels_["oxygen"]->setText(QStringLiteral("%1 %VOL").arg(values["oxygen"].toDouble(), 0, 'f', 1));
    valueLabels_["co2"]->setText(QStringLiteral("%1 ppm").arg(values["co2"].toInt()));
    valueLabels_["h2s"]->setText(QStringLiteral("%1 ppm").arg(values["h2s"].toDouble(), 0, 'f', 1));
    valueLabels_["ch4"]->setText(QStringLiteral("%1 %LEL").arg(values["ch4"].toDouble(), 0, 'f', 1));
    valueLabels_["x"]->setText(values["x"].toString());
    valueLabels_["y"]->setText(values["y"].toString());
    valueLabels_["heading"]->setText(QStringLiteral("%1°").arg(values["heading"].toDouble(), 0, 'f', 1));
    valueLabels_["compass"]->setText(values["compass"].toBool() ? QStringLiteral("有效") : QStringLiteral("无效"));
    valueLabels_["illumination"]->setText(stateText(values["illumination"].toInt()));
    valueLabels_["red"]->setText(stateText(values["red"].toInt()));
    valueLabels_["yellow"]->setText(stateText(values["yellow"].toInt()));
    valueLabels_["green"]->setText(stateText(values["green"].toInt()));
    valueLabels_["alarm_buzzer"]->setText(stateText(values["alarm_buzzer"].toInt()));
    valueLabels_["environment_sequence"]->setText(values["sequence"].toString());
}

void MainWindow::checkHeartbeat()
{
    if (!serial_->isOpen() || lastFrameMs_ == 0) {
        return;
    }
    if (QDateTime::currentMSecsSinceEpoch() - lastFrameMs_ > 3000) {
        setConnectionState(true, QStringLiteral("串口已连接，但状态帧超时"));
    }
}

void MainWindow::appendOperation(const QString &message)
{
    operationLog_->appendPlainText(
        QStringLiteral("[%1] %2").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"), message));
}

void MainWindow::appendFault(const QString &message)
{
    faultLog_->appendPlainText(
        QStringLiteral("[%1] %2").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"), message));
}

void MainWindow::setConnectionState(bool connected, const QString &detail)
{
    connectionStatus_->setText(detail);
    connectionStatus_->setStyleSheet(connected ? QStringLiteral("color:#58f5df")
                                               : QStringLiteral("color:#ff6b6b"));
    connectButton_->setText(serial_->isOpen() ? QStringLiteral("断开")
                                             : QStringLiteral("连接"));
}

QString MainWindow::stateText(int value)
{
    if (value == kUnavailable) {
        return QStringLiteral("不可用");
    }
    return value == 1 ? QStringLiteral("开启/按下") : QStringLiteral("关闭/松开");
}

QString MainWindow::availablePercent(int value)
{
    return value == kUnavailable ? QStringLiteral("不可用")
                                 : QStringLiteral("%1%").arg(value);
}

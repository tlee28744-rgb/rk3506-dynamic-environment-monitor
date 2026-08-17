#include "protocoldecoder.h"

extern "C" {
#include "byte_order.h"
#include "command_codec.h"
#include "frame_codec.h"
}

#include <QString>

namespace {
constexpr qsizetype kFrameSize = PROTOCOL_LONG_FRAME_SIZE;

quint16 readU16(const QByteArray &data, qsizetype offset)
{
    return protocol_read_be16(
        reinterpret_cast<const uint8_t *>(data.constData() + offset));
}

qint16 readI16(const QByteArray &data, qsizetype offset)
{
    return static_cast<qint16>(readU16(data, offset));
}

quint32 readU32(const QByteArray &data, qsizetype offset)
{
    return protocol_read_be32(
        reinterpret_cast<const uint8_t *>(data.constData() + offset));
}
}

ProtocolDecoder::ProtocolDecoder(QObject *parent)
    : QObject(parent)
{
}

void ProtocolDecoder::feed(const QByteArray &data)
{
    if (data.isEmpty()) {
        return;
    }
    buffer_.append(data);
    if (buffer_.size() > 64 * 1024) {
        emit protocolWarning(QStringLiteral("接收缓存超限，已丢弃旧数据"));
        buffer_ = buffer_.right(kFrameSize - 1);
    }
    parseAvailableFrames();
}

int ProtocolDecoder::findNextHeader(const QByteArray &buffer)
{
    const qsizetype device = buffer.indexOf(QByteArray::fromHex("AABB"));
    const qsizetype environment = buffer.indexOf(QByteArray::fromHex("EEFF"));
    const qsizetype ack = buffer.indexOf(QByteArray::fromHex("AA55"));
    qsizetype result = -1;
    for (const qsizetype position : {device, environment, ack}) {
        if (position >= 0 && (result < 0 || position < result)) result = position;
    }
    return static_cast<int>(result);
}

void ProtocolDecoder::parseAvailableFrames()
{
    while (true) {
        const int header = findNextHeader(buffer_);
        if (header < 0) {
            const QByteArray tail = buffer_.right(1);
            buffer_ = (tail == QByteArray::fromHex("AA") ||
                       tail == QByteArray::fromHex("EE"))
                          ? tail
                          : QByteArray();
            return;
        }
        if (header > 0) {
            buffer_.remove(0, header);
        }
        if (buffer_.size() < 3) {
            return;
        }
        const bool isAck = static_cast<quint8>(buffer_[0]) == 0xAA &&
                           static_cast<quint8>(buffer_[1]) == 0x55;
        if (isAck) {
            if (buffer_.size() < PROTOCOL_ACK_FRAME_SIZE) return;
            const QByteArray candidate = buffer_.first(PROTOCOL_ACK_FRAME_SIZE);
            ProtocolControlAck ack{};
            if (protocol_decode_control_ack(
                    reinterpret_cast<const uint8_t *>(candidate.constData()),
                    static_cast<size_t>(candidate.size()), &ack) != PROTOCOL_CODEC_OK) {
                emit protocolWarning(QStringLiteral("控制ACK校验失败，已丢弃候选帧"));
                buffer_.remove(0, 1);
                continue;
            }
            emit controlAckDecoded(ack.function_code, ack.success != 0);
            buffer_.remove(0, PROTOCOL_ACK_FRAME_SIZE);
            continue;
        }
        if (buffer_.size() < 4) return;
        if (static_cast<quint8>(buffer_[3]) != kFrameSize) {
            emit protocolWarning(QStringLiteral("收到非法长度字段，正在重新同步"));
            buffer_.remove(0, 1);
            continue;
        }
        if (buffer_.size() < kFrameSize) {
            return;
        }

        const QByteArray candidate = buffer_.first(kFrameSize);
        const auto *raw = reinterpret_cast<const uint8_t *>(candidate.constData());
        if (!protocol_validate_long_frame(raw,
                                          static_cast<size_t>(candidate.size()))) {
            emit protocolWarning(QStringLiteral("CRC16或帧头校验失败，已丢弃候选帧"));
            buffer_.remove(0, 1);
            continue;
        }
        decodeLongFrame(candidate);
        buffer_.remove(0, kFrameSize);
    }
}

void ProtocolDecoder::decodeLongFrame(const QByteArray &frame)
{
    QVariantMap values;
    values.insert(QStringLiteral("sequence"), readU32(frame, 4));
    const quint8 identifier = static_cast<quint8>(frame[2]);
    if (identifier == PROTOCOL_DEVICE_FRAME_ID) {
        const QString time = QStringLiteral("%1-%2-%3 %4:%5:%6")
                                 .arg(readU16(frame, 8), 4, 10, QLatin1Char('0'))
                                 .arg(static_cast<quint8>(frame[10]), 2, 10, QLatin1Char('0'))
                                 .arg(static_cast<quint8>(frame[11]), 2, 10, QLatin1Char('0'))
                                 .arg(static_cast<quint8>(frame[12]), 2, 10, QLatin1Char('0'))
                                 .arg(static_cast<quint8>(frame[13]), 2, 10, QLatin1Char('0'))
                                 .arg(static_cast<quint8>(frame[14]), 2, 10, QLatin1Char('0'));
        values.insert(QStringLiteral("time"), time);
        values.insert(QStringLiteral("memory_free"), static_cast<quint8>(frame[15]));
        values.insert(QStringLiteral("cpu"), static_cast<quint8>(frame[16]));
        values.insert(QStringLiteral("disk"), static_cast<quint8>(frame[17]));
        values.insert(QStringLiteral("heartbeat"), static_cast<quint8>(frame[18]));
        values.insert(QStringLiteral("key5"), static_cast<quint8>(frame[19]));
        values.insert(QStringLiteral("keyf"), static_cast<quint8>(frame[20]));
        values.insert(QStringLiteral("battery"), static_cast<quint8>(frame[21]));
        values.insert(QStringLiteral("light"), static_cast<quint8>(frame[22]));
        values.insert(QStringLiteral("backlight"), static_cast<quint8>(frame[23]));
        values.insert(QStringLiteral("backlight_level"), static_cast<quint8>(frame[24]));
        values.insert(QStringLiteral("buzzer"), static_cast<quint8>(frame[25]));
        emit deviceFrameDecoded(values);
        return;
    }

    values.insert(QStringLiteral("temperature"), readI16(frame, 8) / 10.0);
    values.insert(QStringLiteral("humidity"), readU16(frame, 10) / 10.0);
    values.insert(QStringLiteral("pressure"), readU16(frame, 12) / 10.0);
    values.insert(QStringLiteral("altitude"), readI16(frame, 14) / 10.0);
    values.insert(QStringLiteral("oxygen"), readU16(frame, 16) / 10.0);
    values.insert(QStringLiteral("co2"), readU16(frame, 18));
    values.insert(QStringLiteral("h2s"), readU16(frame, 20) / 10.0);
    values.insert(QStringLiteral("ch4"), readU16(frame, 22) / 10.0);
    values.insert(QStringLiteral("heading"), readU16(frame, 24) / 10.0);
    values.insert(QStringLiteral("x"), readU16(frame, 26));
    values.insert(QStringLiteral("y"), readU16(frame, 28));
    values.insert(QStringLiteral("compass"), readU16(frame, 30));
    values.insert(QStringLiteral("illumination"), static_cast<quint8>(frame[32]));
    values.insert(QStringLiteral("red"), static_cast<quint8>(frame[33]));
    values.insert(QStringLiteral("yellow"), static_cast<quint8>(frame[34]));
    values.insert(QStringLiteral("green"), static_cast<quint8>(frame[35]));
    values.insert(QStringLiteral("alarm_buzzer"), static_cast<quint8>(frame[36]));
    values.insert(QStringLiteral("touch_valid"), static_cast<quint8>(frame[37]));
    values.insert(QStringLiteral("data_valid"), static_cast<quint8>(frame[38]));
    emit environmentFrameDecoded(values);
}

#ifndef PROTOCOLDECODER_H
#define PROTOCOLDECODER_H

#include <QByteArray>
#include <QObject>
#include <QVariantMap>

class ProtocolDecoder final : public QObject
{
    Q_OBJECT

public:
    explicit ProtocolDecoder(QObject *parent = nullptr);
    void feed(const QByteArray &data);

signals:
    void deviceFrameDecoded(const QVariantMap &values);
    void environmentFrameDecoded(const QVariantMap &values);
    void controlAckDecoded(quint8 functionCode, bool success);
    void protocolWarning(const QString &message);

private:
    QByteArray buffer_;

    void parseAvailableFrames();
    static int findNextHeader(const QByteArray &buffer);
    void decodeLongFrame(const QByteArray &frame);
};

#endif

#include "protocoldecoder.h"

#include <QCoreApplication>
#include <QVariantMap>

#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    ProtocolDecoder decoder;
    int deviceFrames = 0;
    int environmentFrames = 0;
    int warnings = 0;
    int acknowledgements = 0;

    QObject::connect(&decoder, &ProtocolDecoder::deviceFrameDecoded,
                     [&](const QVariantMap &values) {
                         ++deviceFrames;
                         if (values.value(QStringLiteral("cpu")).toInt() != 4 ||
                             values.value(QStringLiteral("sequence")).toUInt() != 1U) {
                             std::fprintf(stderr, "unexpected device values\n");
                             warnings += 100;
                         }
                     });
    QObject::connect(&decoder, &ProtocolDecoder::environmentFrameDecoded,
                     [&](const QVariantMap &values) {
                         ++environmentFrames;
                         if (values.value(QStringLiteral("temperature")).toDouble() != 25.3 ||
                             values.value(QStringLiteral("co2")).toInt() != 800) {
                             std::fprintf(stderr, "unexpected environment values\n");
                             warnings += 100;
                         }
                     });
    QObject::connect(&decoder, &ProtocolDecoder::protocolWarning,
                     [&](const QString &message) {
                         ++warnings;
                         std::fprintf(stderr, "warning: %s\n",
                                      message.toUtf8().constData());
                     });
    QObject::connect(&decoder, &ProtocolDecoder::controlAckDecoded,
                     [&](quint8 functionCode, bool success) {
                         if (functionCode == 0x01 && success) ++acknowledgements;
                     });

    const QByteArray device = QByteArray::fromHex(
        "AABB01300000000107EA08110931094A042602FFFFFFFF010500000000000000"
        "0000000000000000000000000000E3BE");
    const QByteArray environment = QByteArray::fromHex(
        "EEFF21300000000100FD0226279404D200D10320000C002304D203E801F40001"
        "0100000100010100000000000000163D");
    const QByteArray ack = QByteArray::fromHex("AA55010100000069");

    decoder.feed(QByteArrayLiteral("noise") + device.left(9));
    decoder.feed(device.mid(9) + ack.left(3));
    decoder.feed(ack.mid(3) + environment);

    if (deviceFrames != 1 || environmentFrames != 1 || acknowledgements != 1 || warnings != 0) {
        std::fprintf(stderr,
                     "qt_protocol_tests failed: device=%d environment=%d warnings=%d\n",
                     deviceFrames, environmentFrames, warnings);
        return 1;
    }
    std::puts("qt_protocol_tests: PASS");
    return 0;
}

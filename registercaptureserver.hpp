#ifndef REGISTERCAPTURESERVER_HPP
#define REGISTERCAPTURESERVER_HPP

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>

class QTcpServer;
class QTcpSocket;

class RegisterCaptureServer : public QObject {
    Q_OBJECT

  public:
    explicit RegisterCaptureServer(QObject* parent = nullptr);
    ~RegisterCaptureServer() override;

    [[nodiscard]] bool start(QString* error = nullptr);
    void stop();

    [[nodiscard]] QStringList urls() const;
    [[nodiscard]] QString primaryUrl() const;
    [[nodiscard]] QImage leftImage() const { return m_leftImage; }
    [[nodiscard]] QImage rightImage() const { return m_rightImage; }
    [[nodiscard]] bool hasLeft() const { return !m_leftImage.isNull(); }
    [[nodiscard]] bool hasRight() const { return !m_rightImage.isNull(); }

  signals:
    void imageReceived(const QString& side);
    void bothImagesReceived();

  private:
    struct ConnectionState {
        QByteArray buffer;
    };

    void onNewConnection();
    void handleReadyRead(QTcpSocket* socket);
    void processRequest(QTcpSocket* socket, const QByteArray& method, const QByteArray& target,
                        const QHash<QByteArray, QByteArray>& headers, const QByteArray& body);
    static void sendResponse(QTcpSocket* socket, int statusCode, const QByteArray& contentType,
                             const QByteArray& body);
    [[nodiscard]] QByteArray capturePageHtml() const;
    [[nodiscard]] static QStringList localAddresses();

    QTcpServer* m_server = nullptr;
    QHash<QTcpSocket*, ConnectionState> m_connections;
    QString m_token;
    QImage m_leftImage;
    QImage m_rightImage;
};

#endif  // REGISTERCAPTURESERVER_HPP

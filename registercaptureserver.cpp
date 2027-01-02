#include "registercaptureserver.hpp"

#include <QBuffer>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

namespace {

constexpr quint16 kCapturePort = 45337;
constexpr qsizetype kMaxUploadBytes = qsizetype{25} * 1024 * 1024;
constexpr qsizetype kMaxHeaderBytes = qsizetype{64} * 1024;

QByteArray statusText(int statusCode) {
    switch (statusCode) {
        case 200:
            return "OK";
        case 204:
            return "No Content";
        case 400:
            return "Bad Request";
        case 403:
            return "Forbidden";
        case 404:
            return "Not Found";
        case 413:
            return "Payload Too Large";
        case 500:
            return "Internal Server Error";
        default:
            return "OK";
    }
}

QString capturePageTemplate() {
    return QStringLiteral(R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>HMIS Register Capture</title>
<style>
  :root { color-scheme: light; }
  * { box-sizing: border-box; }
  body {
    margin: 0;
    font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
    background: #eef3f7;
    color: #1e293b;
  }
  main { max-width: 560px; margin: 0 auto; padding: 18px 14px 40px; }
  h1 { font-size: 1.25rem; margin: 0 0 6px; color: #0f766e; }
  .hint { margin: 0 0 16px; font-size: 0.92rem; color: #475569; }
  .card {
    background: #fff;
    border-radius: 14px;
    padding: 14px;
    margin-bottom: 14px;
    box-shadow: 0 1px 3px rgba(15, 23, 42, 0.12);
  }
  .card h2 { margin: 0 0 10px; font-size: 1rem; }
  .capture-btn {
    display: flex;
    align-items: center;
    justify-content: center;
    min-height: 58px;
    border-radius: 10px;
    background: #0f766e;
    color: #fff;
    font-weight: 600;
    font-size: 1rem;
    cursor: pointer;
    user-select: none;
  }
  .capture-btn input { display: none; }
  .capture-btn:active { background: #115e59; }
  .status { margin-top: 8px; font-size: 0.88rem; color: #64748b; }
  .status.ok { color: #047857; font-weight: 600; }
  .status.error { color: #b91c1c; }
  img {
    display: none;
    width: 100%;
    margin-top: 10px;
    border-radius: 8px;
    border: 1px solid #cbd5e1;
    max-height: 240px;
    object-fit: contain;
    background: #f8fafc;
  }
  .done {
    display: none;
    padding: 12px 14px;
    border-radius: 10px;
    background: #d1fae5;
    color: #065f46;
    font-weight: 600;
    font-size: 0.95rem;
  }
</style>
</head>
<body>
<main>
  <h1>HMIS Register Capture</h1>
  <p class="hint">Take two clear photos of the register. Keep the ruled rows visible
  and include a small overlap between the left and right halves.</p>
  <section class="card">
    <h2>Left half</h2>
    <label class="capture-btn">Take / choose left photo
      <input id="leftInput" type="file" accept="image/*" capture="environment">
    </label>
    <div class="status" id="leftStatus">Not captured</div>
    <img id="leftPreview" alt="Left photo preview">
  </section>
  <section class="card">
    <h2>Right half</h2>
    <label class="capture-btn">Take / choose right photo
      <input id="rightInput" type="file" accept="image/*" capture="environment">
    </label>
    <div class="status" id="rightStatus">Not captured</div>
    <img id="rightPreview" alt="Right photo preview">
  </section>
  <p class="done" id="doneMessage">Both photos received. Return to HMIS on the computer.</p>
</main>
<script>
const token = '__TOKEN__';
const uploaded = { left: false, right: false };
function updateDone() {
  const done = uploaded.left && uploaded.right;
  document.getElementById('doneMessage').style.display = done ? 'block' : 'none';
}
async function uploadSide(side) {
  const input = document.getElementById(side + 'Input');
  const file = input.files && input.files[0];
  if (!file) return;
  const preview = document.getElementById(side + 'Preview');
  preview.src = URL.createObjectURL(file);
  preview.style.display = 'block';
  const status = document.getElementById(side + 'Status');
  status.textContent = 'Uploading…';
  status.className = 'status';
  uploaded[side] = false;
  updateDone();
  try {
    const response = await fetch('/upload?side=' + side + '&t=' + token, {
      method: 'POST',
      headers: { 'Content-Type': file.type || 'application/octet-stream' },
      body: file
    });
    if (!response.ok) {
      throw new Error(await response.text());
    }
    uploaded[side] = true;
    status.textContent = 'Received ✓';
    status.className = 'status ok';
  } catch (error) {
    status.textContent = 'Upload failed: ' + error.message;
    status.className = 'status error';
    input.value = '';
  }
  updateDone();
}
for (const side of ['left', 'right']) {
  document.getElementById(side + 'Input').addEventListener('change', () => uploadSide(side));
}
</script>
</body>
</html>
)HTML");
}

}  // namespace

RegisterCaptureServer::RegisterCaptureServer(QObject* parent) : QObject(parent) {}

RegisterCaptureServer::~RegisterCaptureServer() { stop(); }

QStringList RegisterCaptureServer::localAddresses() {
    QStringList preferred;
    QStringList others;
    const QList<QHostAddress> addresses = QNetworkInterface::allAddresses();
    for (const QHostAddress& address : addresses) {
        if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback() ||
            address.isLinkLocal()) {
            continue;
        }
        const QString text = address.toString();
        const bool privateRange = text.startsWith("192.168.") || text.startsWith("10.") ||
                                  (text.startsWith("172.") && [&] {
                                      const QStringList parts = text.split('.');
                                      if (parts.size() < 2) {
                                          return false;
                                      }
                                      const int second = parts.at(1).toInt();
                                      return second >= 16 && second <= 31;
                                  }());
        (privateRange ? preferred : others).append(text);
    }
    return preferred + others;
}

bool RegisterCaptureServer::start(QString* error) {
    stop();
    m_token = QUuid::createUuid().toString(QUuid::WithoutBraces).remove('-').left(16);

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &RegisterCaptureServer::onNewConnection);
    if (!m_server->listen(QHostAddress::AnyIPv4, kCapturePort)) {
        if (error != nullptr) {
            *error = QStringLiteral(
                         "Unable to start capture server on port %1: %2\n\n"
                         "Allow port %1 through the firewall once, or close the "
                         "program already using the port.")
                         .arg(kCapturePort)
                         .arg(m_server->errorString());
        }
        m_server->deleteLater();
        m_server = nullptr;
        return false;
    }
    if (localAddresses().isEmpty() && error != nullptr) {
        *error = QStringLiteral(
            "No local network interface was found. Connect the computer to "
            "the same Wi-Fi network as the phone.");
    }
    return true;
}

void RegisterCaptureServer::stop() {
    if (m_server != nullptr) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    for (QTcpSocket* socket : m_connections.keys()) {
        if (socket != nullptr) {
            socket->disconnect(this);
            socket->abort();
            socket->deleteLater();
        }
    }
    m_connections.clear();
}

QStringList RegisterCaptureServer::urls() const {
    QStringList result;
    if (m_server == nullptr) {
        return result;
    }
    const quint16 port = m_server->serverPort();
    for (const QString& address : localAddresses()) {
        result.append(QStringLiteral("http://%1:%2/?t=%3").arg(address).arg(port).arg(m_token));
    }
    return result;
}

QString RegisterCaptureServer::primaryUrl() const {
    const QStringList list = urls();
    return list.isEmpty() ? QString() : list.first();
}

void RegisterCaptureServer::onNewConnection() {
    while (m_server != nullptr && m_server->hasPendingConnections()) {
        QTcpSocket* socket = m_server->nextPendingConnection();
        if (socket == nullptr) {
            continue;
        }
        m_connections.insert(socket, ConnectionState{});
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { handleReadyRead(socket); });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            m_connections.remove(socket);
            socket->deleteLater();
        });
    }
}

void RegisterCaptureServer::handleReadyRead(QTcpSocket* socket) {
    const auto it = m_connections.find(socket);
    if (it == m_connections.end()) {
        socket->abort();
        return;
    }

    it->buffer.append(socket->readAll());
    if (it->buffer.size() > kMaxHeaderBytes && !it->buffer.contains("\r\n\r\n")) {
        sendResponse(socket, 400, "text/plain; charset=utf-8", QByteArray("Request too large"));
        return;
    }

    const qsizetype headerEnd = it->buffer.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        return;
    }

    const QByteArray headerBlock = it->buffer.left(headerEnd);
    const QList<QByteArray> lines = headerBlock.split('\n');
    if (lines.isEmpty()) {
        sendResponse(socket, 400, "text/plain; charset=utf-8", QByteArray("Bad request"));
        return;
    }

    const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
    if (requestLine.size() < 2) {
        sendResponse(socket, 400, "text/plain; charset=utf-8", QByteArray("Bad request"));
        return;
    }

    QHash<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const qsizetype colon = line.indexOf(':');
        if (colon <= 0) {
            continue;
        }
        headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
    }

    const qsizetype contentLength = headers.value("content-length", "0").toLongLong();
    if (contentLength < 0 || contentLength > kMaxUploadBytes) {
        sendResponse(socket, 413, "text/plain; charset=utf-8", QByteArray("Upload too large"));
        return;
    }

    const qsizetype totalExpected = headerEnd + 4 + contentLength;
    if (it->buffer.size() < totalExpected) {
        return;
    }

    const QByteArray& method = requestLine.at(0);
    const QByteArray& target = requestLine.at(1);
    const QByteArray body = it->buffer.mid(headerEnd + 4, contentLength);
    m_connections.remove(socket);
    processRequest(socket, method, target, headers, body);
}

void RegisterCaptureServer::processRequest(QTcpSocket* socket, const QByteArray& method,
                                           const QByteArray& target,
                                           const QHash<QByteArray, QByteArray>& /*headers*/,
                                           const QByteArray& body) {
    const QUrl url(QStringLiteral("http://localhost") + QString::fromLatin1(target));
    const QString path = url.path();
    const QUrlQuery query(url);
    const bool authorized = query.queryItemValue("t") == m_token;

    if (method == "GET" && path == "/favicon.ico") {
        sendResponse(socket, 204, "text/plain", {});
        return;
    }

    if (!authorized) {
        sendResponse(socket, 403, "text/plain; charset=utf-8",
                     QByteArray("Invalid or missing capture token."));
        return;
    }

    if (method == "GET" && path == "/") {
        sendResponse(socket, 200, "text/html; charset=utf-8", capturePageHtml());
        return;
    }

    if (method == "GET" && path == "/state") {
        QJsonObject state;
        state.insert("left", hasLeft());
        state.insert("right", hasRight());
        sendResponse(socket, 200, "application/json",
                     QJsonDocument(state).toJson(QJsonDocument::Compact));
        return;
    }

    if (method == "POST" && path == "/upload") {
        const QString side = query.queryItemValue("side");
        if (side != "left" && side != "right") {
            sendResponse(socket, 400, "text/plain; charset=utf-8", QByteArray("Invalid side"));
            return;
        }
        if (body.isEmpty()) {
            sendResponse(socket, 400, "text/plain; charset=utf-8", QByteArray("Empty upload"));
            return;
        }
        QBuffer imageBuffer;
        imageBuffer.setData(body);
        imageBuffer.open(QIODevice::ReadOnly);
        QImageReader imageReader(&imageBuffer);
        imageReader.setAutoTransform(true);
        const QImage image = imageReader.read();
        if (image.isNull()) {
            sendResponse(socket, 400, "text/plain; charset=utf-8",
                         QByteArray("Unsupported or corrupt image"));
            return;
        }
        if (side == "left") {
            m_leftImage = image;
        } else {
            m_rightImage = image;
        }
        QJsonObject response;
        response.insert("ok", true);
        sendResponse(socket, 200, "application/json",
                     QJsonDocument(response).toJson(QJsonDocument::Compact));
        emit imageReceived(side);
        if (hasLeft() && hasRight()) {
            QTimer::singleShot(250, this, [this] {
                if (hasLeft() && hasRight()) {
                    emit bothImagesReceived();
                }
            });
        }
        return;
    }

    sendResponse(socket, 404, "text/plain; charset=utf-8", QByteArray("Not found"));
}

void RegisterCaptureServer::sendResponse(QTcpSocket* socket, int statusCode,
                                         const QByteArray& contentType, const QByteArray& body) {
    QByteArray response;
    response.append("HTTP/1.1 ");
    response.append(QByteArray::number(statusCode));
    response.append(' ');
    response.append(statusText(statusCode));
    response.append("\r\n");
    if (!contentType.isEmpty()) {
        response.append("Content-Type: ");
        response.append(contentType);
        response.append("\r\n");
    }
    response.append("Content-Length: ");
    response.append(QByteArray::number(body.size()));
    response.append("\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n");
    response.append(body);
    socket->write(response);
    socket->flush();
    socket->disconnectFromHost();
}

QByteArray RegisterCaptureServer::capturePageHtml() const {
    QString html = capturePageTemplate();
    html.replace(QStringLiteral("__TOKEN__"), m_token);
    return html.toUtf8();
}

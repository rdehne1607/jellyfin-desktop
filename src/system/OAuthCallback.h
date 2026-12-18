#pragma once

#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>
#include <functional>

// One short-lived RFC 8252 loopback redirect per authorization attempt.
class OAuthCallback : public QObject
{
public:
  QString begin(const QString& state, std::function<void(QString)> complete)
  {
    cancel();
    static const QRegularExpression stateFormat("^[a-zA-Z0-9_-]{43}$");
    if (!stateFormat.match(state).hasMatch())
      return {};

    auto* listener = new QTcpServer(this);
    if (!listener->listen(QHostAddress::LocalHost, 0))
    {
      listener->deleteLater();
      return {};
    }
    m_listener = listener;
    const QByteArray host = "127.0.0.1:" + QByteArray::number(listener->serverPort());
    const QByteArray origin = "http://" + host;
    QTimer::singleShot(15 * 60 * 1000, listener, [this, listener, complete] {
      if (listener == m_listener)
      {
        cancel();
        complete({});
      }
    });
    connect(listener, &QTcpServer::newConnection, listener, [=, this] {
      while (auto* socket = listener->nextPendingConnection())
      {
        socket->setReadBufferSize(16384);
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        QTimer::singleShot(5000, socket, &QTcpSocket::abort);
        connect(socket, &QTcpSocket::readyRead, listener, [=, this] {
          const auto data = socket->peek(16384);
          const int end = data.indexOf("\r\n\r\n");
          if (end < 0)
            return;
          const auto headers = data.left(end).split('\n');
          const auto line = headers.first().trimmed().split(' ');
          bool hostMatches = false;
          for (const auto& header : headers)
          {
            if (header.toLower().startsWith("host:"))
              hostMatches = header.mid(5).trimmed() == host;
          }
          const auto path = line.value(1);
          const auto url = QUrl::fromEncoded(origin + path, QUrl::StrictMode);
          const auto query = QUrlQuery(url);
          if (m_listener != listener || !hostMatches || line.value(0) != "GET"
              || !path.startsWith("/oauth/callback?") || !url.isValid() || url.hasFragment()
              || query.allQueryItemValues("state") != QStringList{state}
              || (!query.hasQueryItem("code") && !query.hasQueryItem("error")))
          {
            socket->write("HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n");
            socket->disconnectFromHost();
            return;
          }
          // Keep the socket alive until the browser receives the response.
          socket->setParent(this);
          socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\n"
                        "Cache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n"
                        "Return to Jellyfin to finish signing in.");
          socket->disconnectFromHost();
          cancel();
          complete(QString::fromLatin1(url.toEncoded()));
        });
      }
    });
    return QString::fromLatin1(origin + "/oauth/callback");
  }

  void cancel()
  {
    if (m_listener)
    {
      m_listener->close();
      m_listener->deleteLater();
      m_listener = nullptr;
    }
  }

private:
  QTcpServer* m_listener = nullptr;
};

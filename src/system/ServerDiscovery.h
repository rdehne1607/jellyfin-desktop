#pragma once

#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QUdpSocket>
#include <QVariantList>

// One bounded discovery round, shared by concurrent requests. No credentials
// or HTTP requests are sent to advertised addresses during discovery.
class ServerDiscovery : public QObject
{
  Q_OBJECT
public:
  explicit ServerDiscovery(QObject* parent = nullptr);
  static QSet<QHostAddress> destinations();
  void start(const QSet<QHostAddress>& addresses, quint16 port = 7359);

signals:
  void finished(const QVariantList& servers);

private:
  void readReplies();
  QUdpSocket m_socket;
  QTimer m_timeout;
  QSet<QString> m_ids;
  QVariantList m_servers;
  quint16 m_port = 0;
};

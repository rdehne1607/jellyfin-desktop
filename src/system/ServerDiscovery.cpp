#include "ServerDiscovery.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QUrl>

ServerDiscovery::ServerDiscovery(QObject* parent) : QObject(parent)
{
  m_timeout.setSingleShot(true);
  connect(&m_socket, &QUdpSocket::readyRead, this, &ServerDiscovery::readReplies);
  connect(&m_timeout, &QTimer::timeout, this, [this]() {
    m_socket.close();
    emit finished(m_servers);
  });
}

QSet<QHostAddress> ServerDiscovery::destinations()
{
  QSet<QHostAddress> result{QHostAddress::LocalHost};
  for (const auto& network : QNetworkInterface::allInterfaces()) {
    const auto flags = network.flags();
    if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
        || !flags.testFlag(QNetworkInterface::CanBroadcast) || flags.testFlag(QNetworkInterface::IsLoopBack))
      continue;

    for (const auto& entry : network.addressEntries()) {
      if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.broadcast().isNull())
        result.insert(entry.broadcast());
    }
  }
  return result;
}

void ServerDiscovery::start(const QSet<QHostAddress>& addresses, quint16 port)
{
  if (m_timeout.isActive())
    return;

  m_servers.clear();
  m_ids.clear();
  m_port = port;
  bool sent = false;
  if (m_socket.bind(QHostAddress::AnyIPv4, 0)) {
    const QByteArray query("who is JellyfinServer?");
    for (const auto& address : addresses) {
      if (m_socket.writeDatagram(query, address, port) == query.size())
        sent = true;
    }
  }
  m_timeout.start(sent ? 1800 : 0);
}

void ServerDiscovery::readReplies()
{
  while (m_socket.hasPendingDatagrams()) {
    const auto packet = m_socket.receiveDatagram(4097);
    if (packet.senderPort() != m_port || packet.data().size() > 4096 || m_servers.size() >= 64)
      continue;

    const auto response = QJsonDocument::fromJson(packet.data()).object();
    const auto id = response.value("Id").toString().trimmed();
    const auto name = response.value("Name").toString().trimmed();
    const QUrl url(response.value("Address").toString(), QUrl::StrictMode);
    if (id.isEmpty() || id.size() > 128 || m_ids.contains(id) || name.isEmpty() || name.size() > 256
        || !url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasFragment()
        || url.hasQuery() || (url.scheme() != "http" && url.scheme() != "https"))
      continue;

    m_ids.insert(id);
    m_servers.append(QVariantMap{{"Id", id}, {"Name", name}, {"Address", url.toString(QUrl::FullyEncoded)}});
  }
}

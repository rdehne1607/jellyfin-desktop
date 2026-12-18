#include <QNetworkDatagram>
#include <QSignalSpy>
#include <QtTest>
#include "system/ServerDiscovery.h"

class TestServerDiscovery : public QObject
{
  Q_OBJECT
private slots:
  void acceptsOnlyValidUniqueServers();
};

void TestServerDiscovery::acceptsOnlyValidUniqueServers()
{
  // Only send packets to the ephemeral loopback fixture, never to the LAN.
  QUdpSocket fixture;
  QVERIFY(fixture.bind(QHostAddress::LocalHost, 0));
  ServerDiscovery discovery;
  QSignalSpy finished(&discovery, &ServerDiscovery::finished);
  const QSet<QHostAddress> local{QHostAddress::LocalHost};
  discovery.start(local, fixture.localPort());
  discovery.start(local, fixture.localPort());
  QTRY_VERIFY(fixture.hasPendingDatagrams());
  const auto request = fixture.receiveDatagram();
  QCOMPARE(request.data(), QByteArray("who is JellyfinServer?"));
  QVERIFY(!fixture.hasPendingDatagrams());
  for (const auto& response : QList<QByteArray>{
         "invalid JSON", "{}",
         R"({"Id":"1","Name":"invalid","Address":"file:///tmp/invalid"})",
         R"({"Id":"1","Name":"invalid","Address":"http://user:pw@localhost"})",
         R"({"Id":"1","Name":"Cinema","Address":"https://media.local:8920/jellyfin"})",
         R"({"Id":"1","Name":"Duplicate","Address":"http://localhost:8096"})",
         R"({"Id":"2","Name":"Music","Address":"http://127.0.0.1:8097"})"}) {
    QCOMPARE(fixture.writeDatagram(response, request.senderAddress(), request.senderPort()), response.size());
  }
  QVERIFY(finished.wait(4000));
  const auto results = finished.takeFirst().at(0).toList();
  QCOMPARE(results.size(), 2);
  QCOMPARE(results[0].toMap()["Address"].toString(), QString("https://media.local:8920/jellyfin"));
  QCOMPARE(results[1].toMap()["Name"].toString(), QString("Music"));

  discovery.start({});
  QVERIFY(finished.wait(1000));
  QVERIFY(finished.takeFirst().at(0).toList().isEmpty());
}

QTEST_GUILESS_MAIN(TestServerDiscovery)
#include "test_serverdiscovery.moc"

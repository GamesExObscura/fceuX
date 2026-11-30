#include "../../src/drivers/Qt/PrivateChannel.h"
#include "../../src/drivers/Qt/PrivateProtocol.h"
#include <QCoreApplication>
#include <QTcpServer>
#include <QElapsedTimer>
#include <QThread>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

void require(bool ok, const char* reason) { if(!ok) throw std::runtime_error(reason); }
template<class F> bool until(F condition, int ms=5000) {
  QElapsedTimer timer; timer.start();
  while(timer.elapsed()<ms) { QCoreApplication::processEvents(); if(condition())return true; QThread::msleep(1); }
  return false;
}
void test(bool wrong) {
  QTcpServer listener; require(listener.listen(QHostAddress::LocalHost,0),"listen");
  QTcpSocket outgoing; outgoing.connectToHost(QHostAddress::LocalHost, listener.serverPort());
  if(!until([&]{return listener.hasPendingConnections() && outgoing.state()==QAbstractSocket::ConnectedState;})) {
    std::cerr << "connect state=" << outgoing.state() << " error=" << outgoing.errorString().toStdString() << " pending=" << listener.hasPendingConnections() << " port=" << listener.serverPort() << '\n';
    throw std::runtime_error("connect");
  }
  std::unique_ptr<QTcpSocket> incoming(listener.nextPendingConnection());
  const QString secret=QString::fromUtf8("room-tést-秘密-29481");
  PrivateChannel host(incoming.get(),true,secret), guest(&outgoing,false,wrong?QString("wrong-passphrase"):secret);
  QByteArray state(1024*1024,0);for(int i=0;i<state.size();++i)state[i]=char((i*71+i/13)&255);
  require(host.write("",0)==0,"empty write");
  require(host.write(state.constData(),state.size())==state.size(),"send state");
  require(guest.write("guest-input",11)==11,"queue before key");
  if(wrong) {
    require(until([&]{guest.pump();host.pump();return guest.failed();}),"wrong passphrase accepted");
    require(guest.bytesAvailable()==0,"unauthenticated bytes exposed");
    std::cout<<"PASS wrong passphrase rejected before any game data\n";
    return;
  }
  require(until([&]{return outgoing.bytesAvailable()>24;}),"encrypted wire data");
  auto wire=outgoing.peek(outgoing.bytesAvailable());
  require(!wire.contains(secret.toUtf8()) && !wire.contains(state.mid(40,128)),"plaintext leaked");
  require(until([&]{guest.pump();host.pump();return guest.bytesAvailable()==state.size() && host.bytesAvailable()==11;}),"encrypted round trip");
  QByteArray decoded(state.size(),0);require(guest.read(decoded.data(),decoded.size())==decoded.size() && decoded==state,"state corrupted");
  char input[11];require(host.read(input,11)==11 && QByteArray(input,11)=="guest-input","input corrupted");
  require(!guest.failed()&&!host.failed(),"channel failed");
  std::cout<<"PASS encrypted 1 MiB state, Unicode passphrase, queued guest input, no plaintext\n";
}
void protocol_test() {
  netPlayAuthResp auth; std::memset(auth.userName,0,sizeof(auth.userName)); auth.playerId=NETPLAY_PLAYER2; auth.romCrc32=0x12345678; auth.toNetworkByteOrder();
  require(privateMessageValid(&auth,sizeof(auth)),"valid authentication rejected");
  require(!privateMessageValid(&auth,sizeof(auth)-1),"truncated authentication accepted");
  std::memset(auth.pswd,'x',sizeof(auth.pswd)); require(!privateMessageValid(&auth,sizeof(auth)),"unterminated passphrase accepted");
  std::vector<char> bytes(sizeof(netPlayLoadStateResp)+sizeof(netPlayLoadStateResp::CtrlData)+32,0);
  netPlayLoadStateResp state; state.numCtrlFrames=1; state.stateSize=32; state.calcTotalSize(); state.toNetworkByteOrder(); std::memcpy(bytes.data(),&state,sizeof(state));
  require(privateMessageValid(bytes.data(),bytes.size()),"valid state envelope rejected");
  require(!privateMessageValid(bytes.data(),bytes.size()-1),"truncated state accepted");
  auto* msg=reinterpret_cast<netPlayLoadStateResp*>(bytes.data());msg->numCtrlFrames=netPlayByteSwap(0xffffffffu);
  require(!privateMessageValid(bytes.data(),bytes.size()),"overflowing state count accepted");
  netPlayTextMsg<128> text(NETPLAY_ERROR_MSG);text.printf("Wrong game");auto textSize=text.hdr.msgSize;text.toNetworkByteOrder();
  require(privateMessageValid(&text,textSize),"valid error text rejected");
  auto* textBytes=reinterpret_cast<char*>(&text);textBytes[22+10]='x';
  require(!privateMessageValid(&text,textSize),"unterminated error text accepted");
  std::cout<<"PASS production packet validator rejects truncated authentication/state, unterminated secrets and overflowing counts\n";
  QTcpSocket socket; PrivateChannel empty(&socket,false,""); require(empty.failed(),"empty passphrase accepted");
  std::cout<<"PASS mandatory passphrase and zero-length write handling\n";
}
// The production helpers swap byte order using these overloads.
uint16_t netPlayByteSwap(uint16_t v){return qbswap(v);}
uint32_t netPlayByteSwap(uint32_t v){return qbswap(v);}
uint64_t netPlayByteSwap(uint64_t v){return qbswap(v);}
int main(int argc,char**argv){QCoreApplication app(argc,argv);try{test(false);test(true);test(false);protocol_test();require(!PrivateChannel::generatePassphrase().isEmpty(),"random passphrase");std::cout<<"PASS reconnect and random passphrase\n";return 0;}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}

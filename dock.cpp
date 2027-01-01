#include <QtWidgets/QtWidgets>
#include <QtNetwork/QtNetwork>
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")
// OBS 33.0.3 Windows module ABI. Resolve frontend from the host at load time.
#define MODULE_EXPORT extern "C" __declspec(dllexport)
MODULE_EXPORT void obs_module_set_pointer(void*){}
MODULE_EXPORT uint32_t obs_module_ver(){return (33u<<24)|3u;}
MODULE_EXPORT const char *obs_module_description(void){return "Frontroom Multichat";}
namespace {
struct Chat: QWidget {
 QSettings prefs{"Frontroom Recordings","Multichat"};
 QNetworkAccessManager net;
 QThreadPool downloads;
 QTextBrowser *feed=new QTextBrowser;
 QLineEdit *edit=new QLineEdit;
 QComboBox *senderBox=new QComboBox;
 QPushButton *reply=new QPushButton,*resume=new QPushButton("Jump to live");
 QLabel *status[2]={new QLabel,new QLabel},*notice=new QLabel;
 QCheckBox *badges=new QCheckBox("Show badges");
 QCheckBox *show[2]={new QCheckBox("Twitch"),new QCheckBox("Instagram")};
 QSpinBox *size=new QSpinBox,*limit=new QSpinBox;
 QList<QJsonObject> rows;
 QCache<QString,QImage> images{256};
 QSet<QString> pending,failed;
 QString target;
 int trimmed=0;bool follow=true,busy=false;
 Chat(){
  downloads.setMaxThreadCount(2);
  net.setProxy(QNetworkProxy::NoProxy);
  auto root=new QVBoxLayout(this);root->setContentsMargins(4,4,4,4);
  auto bar=new QHBoxLayout;root->addLayout(bar);
  auto config=new QWidget;auto form=new QFormLayout(config);
  for(int i=0;i<2;i++){
   bar->addWidget(status[i]);form->addRow(show[i]);
   show[i]->setChecked(prefs.value(show[i]->text(),true).toBool());
   connect(show[i],&QCheckBox::toggled,this,[this,i](bool v){prefs.setValue(show[i]->text(),v);rebuild();});
  }
  form->addRow(badges);
  badges->setChecked(prefs.value("showBadges",true).toBool());
  connect(badges,&QCheckBox::toggled,this,[this](bool on){prefs.setValue("showBadges",on);rebuild();});
  auto settings=new QToolButton;settings->setText("Settings");settings->setCheckable(true);
  bar->addStretch();bar->addWidget(settings);root->addWidget(config);config->hide();
  connect(settings,&QToolButton::toggled,config,&QWidget::setVisible);
  size->setRange(0,32);size->setSpecialValueText("OBS default");
  size->setValue(prefs.value("font",0).toInt());form->addRow("Font (pt)",size);
  limit->setRange(25,2000);limit->setValue(prefs.value("history",250).toInt());form->addRow("Messages",limit);
  connect(size,&QSpinBox::valueChanged,this,[this](int v){prefs.setValue("font",v);rebuild();});
  connect(limit,&QSpinBox::valueChanged,this,[this](int v){prefs.setValue("history",v);while(rows.size()>v)rows.removeFirst();rebuild();});
  feed->setOpenLinks(false);feed->setUndoRedoEnabled(false);root->addWidget(feed,1);
  root->addWidget(resume);resume->hide();root->addWidget(reply);reply->hide();
  root->addWidget(notice);notice->hide();notice->setWordWrap(true);
  auto line=new QHBoxLayout;root->addLayout(line);
  senderBox->addItems({"Streamer","Bot"});line->addWidget(senderBox);
  edit->setPlaceholderText("Message Twitch");edit->setMaxLength(500);line->addWidget(edit,1);
  connect(edit,&QLineEdit::returnPressed,this,[this]{send();});
  connect(reply,&QPushButton::clicked,this,[this]{target.clear();reply->hide();});
  connect(feed,&QTextBrowser::anchorClicked,this,[this](QUrl u){
   for(auto m:rows)if(!m["ig"].toBool()&&m["id"].toString()==u.path()){
    target=u.path();reply->setText("Reply to "+m["name"].toString()+"  ×");reply->show();edit->setFocus();break;}
  });
  auto scroll=feed->verticalScrollBar();
  connect(scroll,&QScrollBar::valueChanged,this,[this,scroll](int v){if(!busy){follow=v>=scroll->maximum()-1;resume->setVisible(!follow);}});
  connect(scroll,&QScrollBar::rangeChanged,this,[this,scroll](int,int hi){if(follow&&!busy)scroll->setValue(hi);});
  connect(resume,&QPushButton::clicked,this,[this,scroll]{follow=true;resume->hide();scroll->setValue(scroll->maximum());});
  open(0);open(1);
 }
 void send(){
  auto text=edit->text().trimmed();if(text.isEmpty())return;
  QNetworkRequest req(QUrl("http://127.0.0.1:18765/send"));
  req.setRawHeader("X-Frontroom","1");req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setTransferTimeout(8000);
  auto r=net.post(req,QJsonDocument(QJsonObject{{"text",text},{"bot",senderBox->currentIndex()==1},{"reply",target}}).toJson(QJsonDocument::Compact));
  edit->setEnabled(false);notice->hide();
  connect(r,&QNetworkReply::finished,this,[this,r]{
   int code=r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
   if(code==204){edit->clear();reply->click();}
   else{notice->setText(code==409?"Bot disconnected":code==400?"Check message. Slash commands disabled.":"Send unconfirmed. Check Twitch before retrying.");notice->show();}
   edit->setEnabled(true);edit->setFocus();r->deleteLater();
  });
 }
 void open(int i){
  QString label=i?"IG":"Twitch";status[i]->setText(label+" …");
  QNetworkRequest req(QUrl(i?"http://127.0.0.1:8765/chat/events":"http://127.0.0.1:18765/events"));
  req.setRawHeader("X-Frontroom","1");req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
  auto r=net.get(req);
  connect(r,&QNetworkReply::readyRead,this,[this,i,r,label]{
   if(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200){r->readAll();return;}
   status[i]->setText(label+" ✓");
   while(r->canReadLine()){
    auto line=r->readLine();if(!line.startsWith("data:"))continue;
    auto m=QJsonDocument::fromJson(line.mid(5)).object();
    if(!i)add(m);else if(m["kind"]=="history"){for(auto a:m["messages"].toArray())instagram(a.toObject());}
    else instagram(m["message"].toObject());
   }
  });
  connect(r,&QNetworkReply::finished,this,[this,i,r,label]{r->deleteLater();status[i]->setText(label+" offline");QTimer::singleShot(4000,this,[this,i]{open(i);});});
 }
 void instagram(QJsonObject m){
  if(m["platform"]=="instagram")add({{"ig",true},{"name",m["displayName"]},{"text",m["message"]},{"time",m["timestamp"]}});
 }
 void add(QJsonObject m){
  if(m["text"].toString().isEmpty())return;
  for(auto &old:std::as_const(rows))if(old==m||(!m["id"].toString().isEmpty()&&old["id"]==m["id"]))return;
  rows<<m;
  if(rows.size()>limit->value()){
   if(++trimmed>=250){trimmed=0;rows.removeFirst();rebuild();return;}
   auto first=rows.takeFirst();
   if(show[first["ig"].toBool()]->isChecked()){
    busy=true;QTextCursor c(feed->document());c.movePosition(QTextCursor::NextBlock,QTextCursor::KeepAnchor);c.removeSelectedText();
    if(feed->document()->blockCount()==1&&!feed->document()->isEmpty()&&c.atStart()){
     bool any=false;for(int j=0;j<rows.size()-1;j++)any|=show[rows[j]["ig"].toBool()]->isChecked();
     if(!any)feed->clear();
    }
    busy=false;
   }
  }
  draw(m);
 }
 void rebuild(){
  busy=true;int pos=feed->verticalScrollBar()->value();feed->clear();
  for(auto &m:std::as_const(rows))draw(m);
  auto scroll=feed->verticalScrollBar();scroll->setValue(follow?scroll->maximum():pos);busy=false;
 }

 void fetch(QString key){
  QUrl u(key);
  static const QStringList hosts={"static-cdn.jtvnw.net","cdn.betterttv.net","cdn.7tv.app","cdn.frankerfacez.com","cdn.7tv.io"};
  if(pending.contains(key)||pending.size()>=12||failed.contains(key)||u.scheme()!="https"||!hosts.contains(u.host())||u.port(443)!=443||!u.userInfo().isEmpty())return;
  pending.insert(key);
  downloads.start([this,key,u]{
   QByteArray bytes;
   auto s=WinHttpOpen(L"FrontroomMultichat/1",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0);
   if(s){
    WinHttpSetTimeouts(s,2500,2500,2500,4000);
    auto h=WinHttpConnect(s,u.host().toStdWString().c_str(),443,0);
    if(h){
     auto path=u.toString(QUrl::RemoveScheme|QUrl::RemoveAuthority|QUrl::RemoveFragment|QUrl::FullyEncoded);
     auto r=WinHttpOpenRequest(h,L"GET",path.toStdWString().c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE);
     if(r){
      DWORD no=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES,code=0,len=sizeof(code);
      if(WinHttpSetOption(r,WINHTTP_OPTION_DISABLE_FEATURE,&no,sizeof(no))&&WinHttpSendRequest(r,nullptr,0,nullptr,0,0,0)&&WinHttpReceiveResponse(r,nullptr)&&WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&len,nullptr)&&code==200){
       char buf[8192];DWORD n=0;
       while(WinHttpReadData(r,buf,sizeof(buf),&n)&&n){
        bytes.append(buf,int(n));if(bytes.size()>524288){bytes.clear();break;}
       }
      }
      WinHttpCloseHandle(r);
     }
     WinHttpCloseHandle(h);
    }
    WinHttpCloseHandle(s);
   }
   QImage img;QBuffer buffer(&bytes);buffer.open(QIODevice::ReadOnly);
   QImageReader reader(&buffer);auto sz=reader.size();
   if(sz.isValid()&&sz.width()<=512&&sz.height()<=512)img=reader.read();
   QMetaObject::invokeMethod(this,[this,key,img]{
   pending.remove(key);
   if(img.isNull()){if(failed.size()>512)failed.clear();failed.insert(key);return;}
   images.insert(key,new QImage(img.scaledToHeight(32,Qt::SmoothTransformation)));
   for(auto b=feed->document()->begin();b.isValid();b=b.next()){
    auto data=static_cast<Row*>(b.userData());if(!data||!data->links.contains(key))continue;
    QTextCursor c(b);
    c.setPosition(b.position());c.setPosition(b.position()+b.length()-1,QTextCursor::KeepAnchor);
    auto m=data->message;c.removeSelectedText();render(c,m);
   }
   },Qt::QueuedConnection);
  });
 }
 ~Chat() override { downloads.clear();downloads.waitForDone(); }
 struct Row:QTextBlockUserData{QJsonObject message;QSet<QString> links;};
 void draw(QJsonObject m){
  if(!show[m["ig"].toBool()]->isChecked())return;
  bool prev=busy;busy=true;QTextCursor c(feed->document());c.movePosition(QTextCursor::End);
  if(!feed->document()->isEmpty())c.insertBlock();render(c,m);
  if(follow&&!prev)feed->verticalScrollBar()->setValue(feed->verticalScrollBar()->maximum());busy=prev;
 }
 void render(QTextCursor &c,QJsonObject m){
  auto data=new Row;data->message=m;c.block().setUserData(data);
  bool ig=m["ig"].toBool();QTextCharFormat base;if(size->value())base.setFontPointSize(size->value());
  auto icon=base;icon.setForeground(QColor(ig?"#e1306c":"#9146ff"));icon.setFontWeight(QFont::Bold);
  c.insertText(ig?"◎ IG ":"◩ TW ",icon);
  c.insertText(QDateTime::fromMSecsSinceEpoch(m["time"].toInteger()).toString("HH:mm "),base);
  if(badges->isChecked())for(auto b:m["badges"].toArray())if(!b.toString().isEmpty())c.insertText("["+b.toString()+"] ",base);
  auto name=base;name.setFontWeight(QFont::Bold);
  QColor color(m["color"].toString());if(!color.isValid())color=icon.foreground().color();
  bool dark=feed->palette().base().color().lightness()<128;
  if(dark&&color.lightness()<136)color=color.lighter(165);
  if(!dark&&color.lightness()>125)color=color.darker(155);
  name.setForeground(color);
  if(!ig&&!m["id"].toString().isEmpty()){name.setAnchor(true);name.setAnchorHref("reply:"+m["id"].toString());name.setToolTip("Reply on Twitch");}
  c.insertText(m["name"].toString(),name);c.insertText("  ",base);
  auto text=m["text"].toString();int start=0;
  for(auto v:m["emotes"].toArray()){
   auto a=v.toArray();if(a.size()!=2)continue;
   auto code=a[0].toString(),key=a[1].toString();int at=text.indexOf(code,start);if(at<0||code.isEmpty())continue;
   if(auto im=images.object(key)){
    c.insertText(text.mid(start,at-start),base);
    QTextImageFormat fmt;fmt.setName(key);fmt.setToolTip(code);fmt.setHeight(22);fmt.setWidth(22.*im->width()/im->height());
    feed->document()->addResource(QTextDocument::ImageResource,QUrl(key),*im);c.insertImage(fmt);
   }else{data->links.insert(key);fetch(key);c.insertText(text.mid(start,at-start+code.size()),base);}
   start=at+code.size();
  }
  c.insertText(text.mid(start),base);
 }
};
}
MODULE_EXPORT bool obs_module_load(){
 auto add=reinterpret_cast<bool(*)(const char*,const char*,void*)>(GetProcAddress(GetModuleHandleW(L"obs-frontend-api.dll"),"obs_frontend_add_dock_by_id"));
 if(!add)return false;auto w=new Chat;
 if(add("frontroom-multichat","Frontroom Multichat",w))return true;
 delete w;return false;
}


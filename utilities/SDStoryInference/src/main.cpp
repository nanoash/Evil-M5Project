// Independent offline story generator. No networking, tool dispatch or command execution.
// Model format: legacy llama2.c FP32, Stories260K, MIT model repository.
#include <Arduino.h>
#include <M5Cardputer.h>
#include <SPI.h>
#include <SD.h>
#include <cmath>
#include <cstring>
#include <esp_system.h>
namespace {
constexpr int D=64,HMAX=256,L=5,NH=8,NKV=4,KD=32,V=512,CTX=64,HS=D/NH;
constexpr const char* MODEL="/stories260K.bin";
constexpr const char* TOK="/tok512.bin";
File model;
int hidden=0,seq=0;
bool shared=false,ioOK=false;
size_t emb,an,wq,wk,wv,wo,fn,w1,w2,w3,fin,cls;
float x[D],xb[D],q[D],k[KD],v[KD],out[D],h[HMAX],g[HMAX],logits[V];
float kc[L][CTX][KD],vc[L][CTX][KD],att[CTX],norm[D];
float block[8*HMAX];
char strings[16000]; uint16_t off[V]; float score[V]; size_t used=0;
bool readAt(size_t byte,void* dest,size_t n){
  if(!ioOK || byte>model.size() || n>model.size()-byte || !model.seek(byte) || model.read((uint8_t*)dest,n)!=n){ioOK=false;return false;} return true;
}
size_t take(size_t& p,size_t n){size_t r=p;p+=n*4;return r;}
bool load(){
  model=SD.open(MODEL,FILE_READ); if(!model)return false; ioOK=true;
  int32_t hd[7]; if(!readAt(0,hd,sizeof(hd)))return false;
  if(hd[0]!=D||hd[1]<1||hd[1]>HMAX||hd[2]!=L||hd[3]!=NH||hd[4]!=NKV||
     (hd[5]!=V&&hd[5]!=-V)||hd[6]<CTX||hd[6]>4096)return false;
  hidden=hd[1];seq=hd[6];shared=hd[5]>0;
  size_t p=sizeof(hd);
  emb=take(p,V*D);an=take(p,L*D);wq=take(p,L*D*D);wk=take(p,L*KD*D);
  wv=take(p,L*KD*D);wo=take(p,L*D*D);fn=take(p,L*D);
  w1=take(p,L*hidden*D);w2=take(p,L*D*hidden);w3=take(p,L*hidden*D);
  fin=take(p,D);take(p,seq*HS/2);take(p,seq*HS/2);
  cls=shared?emb:take(p,V*D);if(p>model.size())return false;
  File f=SD.open(TOK,FILE_READ);if(!f)return false;
  int32_t maxlen;if(f.read((uint8_t*)&maxlen,4)!=4||maxlen<1||maxlen>128){f.close();return false;}
  used=0;
  for(int i=0;i<V;i++){
    int32_t n;
    if(f.read((uint8_t*)&score[i],4)!=4||f.read((uint8_t*)&n,4)!=4||
        n<0||n>maxlen||used+n+1>sizeof(strings)){f.close();return false;}
    off[i]=used;
    if(f.read((uint8_t*)strings+used,n)!=(size_t)n){f.close();return false;}
    used+=n;strings[used++]=0;
  }
  f.close();return true;
}
const char* piece(int i){return strings+off[i];}
int lookup(const char* s){for(int i=0;i<V;i++)if(!strcmp(piece(i),s))return i;return -1;}
int encode(const String& prompt,int* tok){
  int n=0;tok[n++]=1;
  // Space prefix matches llama2.c's legacy tokenizer.
  int sp=lookup(" "); if(sp>=0)tok[n++]=sp;
  for(size_t j=0;j<prompt.length()&&n<CTX-16;j++){
    unsigned char c=prompt[j];char b[2]={(char)c,0};
    int id=lookup(b);if(id<0)id=(int)c+3;
    if(id<0||id>=V)return 0;
    tok[n++]=id;
  }
  while(n>2){
    int best=-1,merged=-1;float bs=-1e30f;
    for(int i=1;i<n-1;i++){
      char b[260];size_t a=strlen(piece(tok[i])),c=strlen(piece(tok[i+1]));
      if(a+c>=sizeof(b))continue;
      memcpy(b,piece(tok[i]),a);memcpy(b+a,piece(tok[i+1]),c+1);
      int id=lookup(b);if(id>=0&&score[id]>bs){best=i;merged=id;bs=score[id];}
    }
    if(best<0)break;tok[best]=merged;
    memmove(tok+best+1,tok+best+2,(n-best-2)*sizeof(int));n--;
  }
  return n;
}
bool rms(float* dst,const float* src,size_t pos){
  if(!readAt(pos,norm,sizeof(norm)))return false;
  float ss=0;for(int i=0;i<D;i++)ss+=src[i]*src[i];
  float inv=1.0f/sqrtf(ss/D+1e-5f);
  for(int i=0;i<D;i++)dst[i]=norm[i]*src[i]*inv;return true;
}
bool mat(float* dst,const float* src,size_t pos,int n,int rows){
  for(int j=0;j<rows;j+=8){
    int count=min(8,rows-j);if(!readAt(pos+size_t(j)*n*4,block,count*n*4))return false;
    for(int r=0;r<count;r++){float sum=0;for(int i=0;i<n;i++)sum+=src[i]*block[r*n+i];dst[j+r]=sum;}
    yield();
  }return true;
}
bool step(int token,int t){
  if(token<0||token>=V||t<0||t>=CTX)return false;
  if(!readAt(emb+size_t(token)*D*4,x,sizeof(x)))return false;
  for(int l=0;l<L;l++){
    if(!rms(xb,x,an+l*D*4)||!mat(q,xb,wq+l*D*D*4,D,D)||
       !mat(k,xb,wk+l*KD*D*4,D,KD)||!mat(v,xb,wv+l*KD*D*4,D,KD))return false;
    for(int i=0;i<D;i+=2){
      float angle=t/powf(10000.0f,float(i%HS)/HS),c=cosf(angle),s=sinf(angle);
      float a=q[i],b=q[i+1];q[i]=a*c-b*s;q[i+1]=a*s+b*c;
      if(i<KD){a=k[i];b=k[i+1];k[i]=a*c-b*s;k[i+1]=a*s+b*c;}
    }
    memcpy(kc[l][t],k,sizeof(k));memcpy(vc[l][t],v,sizeof(v));
    for(int head=0;head<NH;head++){
      int kvhead=head/(NH/NKV);float mx=-1e30f;
      for(int j=0;j<=t;j++){float sum=0;for(int a=0;a<HS;a++)sum+=q[head*HS+a]*kc[l][j][kvhead*HS+a];att[j]=sum/sqrtf(float(HS));mx=fmaxf(mx,att[j]);}
      float z=0;for(int j=0;j<=t;j++){att[j]=expf(att[j]-mx);z+=att[j];}
      for(int a=0;a<HS;a++){float sum=0;for(int j=0;j<=t;j++)sum+=att[j]/z*vc[l][j][kvhead*HS+a];xb[head*HS+a]=sum;}
    }
    if(!mat(out,xb,wo+l*D*D*4,D,D))return false;
    for(int i=0;i<D;i++)x[i]+=out[i];
    if(!rms(xb,x,fn+l*D*4)||!mat(h,xb,w1+l*hidden*D*4,D,hidden)||
       !mat(g,xb,w3+l*hidden*D*4,D,hidden))return false;
    for(int i=0;i<hidden;i++)h[i]=(h[i]/(1.0f+expf(-h[i])))*g[i];
    if(!mat(out,h,w2+l*D*hidden*4,hidden,D))return false;
    for(int i=0;i<D;i++)x[i]+=out[i];
  }
  return rms(xb,x,fin)&&mat(logits,xb,cls,D,V);
}
int sample(){int best=0;for(int i=1;i<V;i++)if(logits[i]>logits[best])best=i;return best;}
void screen(const String& s){
  auto& d=M5Cardputer.Display;d.fillScreen(TFT_BLACK);d.setCursor(0,0);d.setTextColor(TFT_WHITE);d.setTextSize(1);d.setTextWrap(true);d.print(s);
}
void waitRelease(){do{M5Cardputer.update();delay(15);}while(M5Cardputer.Keyboard.isPressed());}
String input(){
  String s;screen("SD Story LLM\nType a short story opening.\nEnter: generate\n\n");
  waitRelease();
  while(true){M5Cardputer.update();if(M5Cardputer.Keyboard.isChange()&&M5Cardputer.Keyboard.isPressed()){
    auto keys=M5Cardputer.Keyboard.keysState();
    if(keys.enter)return s.length()?s:String("Once upon a time");
    if(keys.del&&s.length())s.remove(s.length()-1);
    for(char c:keys.word)if(c>=32&&c<127&&s.length()<40)s+=c;
    screen("SD Story LLM\nEnter: generate\n\n"+s);
  }delay(10);}
}
void generate(const String& s){
  int tokens[CTX];int n=encode(s,tokens);
  if(n<=0){screen("Tokenizer error");return;}
  String text=s;unsigned long start=millis();int made=0;bool ok=true;
  for(int i=0;i<CTX-1;i++){
    int tok=i<n?tokens[i]:tokens[i];if(!step(tok,i)){ok=false;break;}
    if(i>=n-1){
      int next=sample();if(next<=2)break;tokens[i+1]=next;
      const char* p=piece(next);if(strlen(p)==6&&p[0]=='<'&&p[1]=='0'&&p[2]=='x'&&p[5]=='>'){
        char c=(char)strtoul(p+3,nullptr,16);if(c>=32&&c<127)text+=c;
      }else text+=p;
      made++;String tail=text.length()>300?text.substring(text.length()-300):text;
      screen("Generated "+String(made)+" tokens\n"+tail);
      Serial.print(p);
      if(made>=24)break;
    }
  }
  float seconds=(millis()-start)/1000.0f;
  String tail=text.length()>235?text.substring(text.length()-235):text;
  screen(String(ok?"Done":"SD read error")+" | "+String(made)+" tokens / "+String(seconds,1)+"s\n"+tail+"\nEnter: again");
  Serial.println();
}
}
void setup(){
  auto cfg=M5.config();M5Cardputer.begin(cfg,true);M5Cardputer.Display.setRotation(1);Serial.begin(115200);
  SPI.begin(40,39,14,12);
  if(!SD.begin(12,SPI,10000000)||!load()){
    screen("Model load failed.\nCopy stories260K.bin and tok512.bin\nto SD root. Reboot.");
    while(true)delay(100);
  }
  screen("SD Story LLM ready.\nModel weights streamed from SD.\nEnter: start");
}
void loop(){
  String s=input();generate(s);waitRelease();
  while(true){M5Cardputer.update();if(M5Cardputer.Keyboard.isPressed()&&M5Cardputer.Keyboard.keysState().enter)break;delay(15);}
}

#include "strona.h"

#include <WiFi.h>
#include <WebServer.h>

// ---------- Ustawienia ----------

static const char* NAZWA_WIFI = "TRIAGE";
static const char* HASLO_WIFI = "triage2026";   // min. 8 znakow, zmien przed demo jesli chcesz
static constexpr int MAKS_PACJENTOW = 30;
static constexpr int MAKS_KOMEND = 8;
static constexpr int MAKS_DLUGOSC_TEKSTU = 30;
static constexpr int KOD_WEZWANIE = 4;
static constexpr int KOD_SOS = 5;
static constexpr unsigned long CISZA_MS = 60000;  // po tylu ms bez wiadomosci: "brak sygnalu"
static constexpr int POLA_POMIARU = 10;          // TRI;id;nr;tetno;spo2;temp;wynik;alarm;bateria;sprawdzil

// ---------- Kopia danych pacjentow (oryginal jest w zawieszce) ----------

struct Pacjent {
  String id;                        // np. "P3"
  int nr = -1;                      // numer ostatniej wiadomosci
  int tetno = -1;                   // -1 = brak odczytu
  int spo2 = -1;
  float temperatura = NAN;
  int wynik = -1;
  int kodAlarmu = 0;                // 0 brak, 1 pogorszenie, 3 popraw czujnik
  int bateria = -1;
  String sprawdzil = "-";           // np. "L1"
  unsigned long sprawdzonyKiedy = 0;  // millis() gdy zmienil sie "sprawdzil", 0 = nigdy
  unsigned long ostatniaWiadomosc = 0;
  int rssi = 0;
  char kolor = '-';                 // nadaje lekarz na tablecie
  bool kolorPotwierdzony = true;
  String imie = "NN";
  String miejsce = "";
  bool danePotwierdzone = true;
  bool szukany = false;             // wyslano ZNAJDZ, czekamy na brelok
  bool wezwaniePrzyjete = false;
};

static Pacjent pacjenci[MAKS_PACJENTOW];
static int liczbaPacjentow = 0;

// ---------- Kolejka komend dla O2 ----------

static String kolejka[MAKS_KOMEND];
static int poczatekKolejki = 0;
static int dlugoscKolejki = 0;

static WebServer serwer(80);

// ---------- Strona dla tabletu (HTML + CSS + JS w jednym) ----------

static const char STRONA_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="pl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Triage</title>
<style>
body{margin:0;font-family:system-ui,sans-serif;background:#111;color:#eee}
header{display:flex;gap:12px;justify-content:space-between;align-items:center;padding:10px 14px;background:#222;position:sticky;top:0}
h1{margin:0;font-size:22px}
#stan{font-size:14px;color:#aaa}
#start{font-size:20px;padding:12px 18px;background:#2a7;color:#fff;border:0;border-radius:8px}
main{padding:10px;display:grid;gap:10px}
.k{background:#1d1d1d;border-radius:10px;padding:12px;border-left:14px solid #555}
.k.G{border-left-color:#2b2}.k.Y{border-left-color:#eb2}.k.R{border-left-color:#e22}.k.K{border-left-color:#000;opacity:.7}
.k.alarm{animation:mig 1s infinite}
.k.czujnik{background:#3a3300}
.k.cisza{opacity:.5}
@keyframes mig{0%,100%{background:#5a0d0d}50%{background:#9a1010}}
.w1{display:flex;justify-content:space-between;align-items:center;font-size:20px}
.w2{font-size:24px;margin:8px 0;display:flex;gap:22px;flex-wrap:wrap}
.w3{font-size:15px;color:#ccc;display:flex;gap:14px;flex-wrap:wrap}
.pill{padding:4px 12px;border-radius:14px;font-weight:bold;font-size:16px}
.pG{background:#2b2;color:#000}.pY{background:#eb2;color:#000}.pR{background:#e22}.pK{background:#000;border:2px solid #fff}.p-{background:#444}
.uwaga{color:#ff6;font-weight:bold}.zle{color:#f66;font-weight:bold}
.akcje{margin-top:10px;display:flex;gap:8px;flex-wrap:wrap}
.akcje button{font-size:16px;padding:10px 14px;border:0;border-radius:8px;color:#000}
.bG{background:#2b2}.bY{background:#eb2}.bR{background:#e22;color:#fff!important}.bK{background:#000;color:#fff!important;border:2px solid #fff!important}
.bZ{background:#39f}.bD{background:#bbb}.bW{background:#fff;font-weight:bold}
#pusto{color:#888;text-align:center;padding:40px}
#okno{display:none;position:fixed;inset:0;background:rgba(0,0,0,.75);align-items:center;justify-content:center;z-index:10}
#okno.widoczne{display:flex}
#okno form{background:#222;padding:18px;border-radius:12px;width:min(440px,92vw);display:grid;gap:14px}
#okno h2{margin:0;font-size:22px}
#okno label{display:grid;gap:6px;font-size:16px}
#okno input{font-size:20px;padding:10px;border-radius:8px;border:1px solid #555;background:#111;color:#eee}
</style></head><body>
<header><div><h1>Triage</h1><div id="stan">łączenie…</div></div>
<button id="start">Start monitoringu</button></header>
<main id="lista"><div id="pusto">Czekam na pierwsze zawieszki…</div></main>
<div id="okno"><form id="formDane">
<h2 id="oknoTytul">Dane pacjenta</h2>
<label>Imię i nazwisko<input id="pImie" maxlength="30" placeholder="puste = NN" autocomplete="off"></label>
<label>Miejsce<input id="pMiejsce" maxlength="30" placeholder="np. przy wejściu B" autocomplete="off"></label>
<div class="akcje"><button type="submit" class="bG">Zapisz</button><button type="button" id="anuluj" class="bD">Anuluj</button></div>
</form></div>
<script>
const NAZWY={G:'ZIELONY',Y:'ŻÓŁTY',R:'CZERWONY',K:'CZARNY','-':'BRAK KOLORU'};
let audio=null,dane=[],licznik=0;

function esc(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
function temu(s){return s<60?s+' s temu':Math.floor(s/60)+' min temu'}
function brak(v,j){return v===null||v<0?'–':v+j}
function cisza(p){return p.ciszaSek>60}
function wezwanie(p){return p.alarm==4||p.alarm==5}
function alarm1(p){if(cisza(p))return false;if(wezwanie(p))return !p.wezPrzyj;return p.alarm==1&&p.kolor!='K'}
function priorytet(p){if(p.alarm==5&&alarm1(p))return 2000;if(p.kolor=='K'&&!wezwanie(p))return -100;return (alarm1(p)?1000:0)+p.wynik}

function pisk(czest,ms,glosnosc){
  if(!audio)return;
  const o=audio.createOscillator(),g=audio.createGain();
  o.frequency.value=czest;g.gain.value=glosnosc;
  o.connect(g);g.connect(audio.destination);
  o.start();o.stop(audio.currentTime+ms/1000);
}

document.getElementById('start').onclick=function(){
  audio=new (window.AudioContext||window.webkitAudioContext)();
  pisk(660,150,0.3);
  this.style.display='none';
};

function karta(p){
  let klasy='k '+p.kolor;
  let stan='stabilny';
  if(cisza(p)){klasy+=' cisza';stan='<span class="zle">BRAK SYGNAŁU '+temu(p.ciszaSek)+'</span>'}
  else if(wezwanie(p)){
    if(!p.wezPrzyj)klasy+=' alarm';
    stan='<span class="zle">'+(p.alarm==5?'SOS: PACJENT W ZŁYM STANIE':'PACJENT WZYWA LEKARZA')+'</span>'+(p.wezPrzyj?' · przyjęte (wysyłanie…)':'');
  }
  else if(p.kolor=='K'){stan='CZARNY'}
  else if(p.alarm==1){klasy+=' alarm';stan='<span class="zle">ALARM: SPRAWDŹ</span>'}
  else if(p.alarm==3){klasy+=' czujnik';stan='<span class="uwaga">POPRAW CZUJNIK</span>'}
  if(p.szukany)stan+=' · <span class="uwaga">SZUKANY</span>';
  const sprawdzony=p.sprawdzonySek===null?'jeszcze nie sprawdzony':'sprawdzony: '+esc(p.sprawdzil)+', '+temu(p.sprawdzonySek);
  return '<div class="'+klasy+'">'+
   '<div class="w1"><div><b>'+esc(p.id)+'</b> '+esc(p.imie)+(p.danePotw?'':' <small>(wysyłanie…)</small>')+
     (p.miejsce?' · <small>'+esc(p.miejsce)+'</small>':'')+'</div>'+
   '<div><span class="pill p'+p.kolor+'">'+NAZWY[p.kolor]+'</span>'+(p.kolorPotw?'':' <small>(wysyłanie…)</small>')+'</div></div>'+
   '<div class="w2"><span>HR '+brak(p.tetno,'')+'</span><span>SpO₂ '+brak(p.spo2,'%')+'</span>'+
     '<span>'+(p.temp===null?'–':p.temp.toFixed(1)+'°C')+'</span><span>Wynik '+brak(p.wynik,'')+'</span></div>'+
   '<div class="w3"><span>'+stan+'</span><span>'+sprawdzony+'</span><span>bateria '+brak(p.bateria,'%')+'</span>'+
     '<span>sygnał '+temu(p.ciszaSek)+' ('+p.rssi+' dBm)</span></div>'+
   '<div class="akcje">'+
     (wezwanie(p)&&!p.wezPrzyj?'<button class="bW" data-a="wezok" data-id="'+esc(p.id)+'">Przyjmij wezwanie</button>':'')+
     '<button class="bG" data-a="kolor" data-k="G" data-id="'+esc(p.id)+'">Zielony</button>'+
     '<button class="bY" data-a="kolor" data-k="Y" data-id="'+esc(p.id)+'">Żółty</button>'+
     '<button class="bR" data-a="kolor" data-k="R" data-id="'+esc(p.id)+'">Czerwony</button>'+
     '<button class="bK" data-a="kolor" data-k="K" data-id="'+esc(p.id)+'">Czarny</button>'+
     '<button class="bZ" data-a="znajdz" data-id="'+esc(p.id)+'">Znajdź</button>'+
     '<button class="bD" data-a="dane" data-id="'+esc(p.id)+'">Dane</button>'+
   '</div></div>';
}

function rysuj(){
  const lista=document.getElementById('lista');
  if(dane.length==0){lista.innerHTML='<div id="pusto">Czekam na pierwsze zawieszki…</div>';return}
  dane.sort((a,b)=>priorytet(b)-priorytet(a));
  lista.innerHTML=dane.map(karta).join('');
}

function wyslij(adres,pola){
  fetch(adres,{method:'POST',body:new URLSearchParams(pola)})
    .then(r=>{if(!r.ok)r.text().then(t=>alert('Nie wysłano: '+t))})
    .catch(()=>alert('Brak połączenia z bramką'));
}

document.getElementById('lista').onclick=function(e){
  const b=e.target.closest('button');if(!b)return;
  const id=b.dataset.id,p=dane.find(x=>x.id==id);
  if(b.dataset.a=='kolor'){
    if(b.dataset.k=='K'&&!confirm('Ustawić CZARNY dla '+id+'? Zawieszka przestanie alarmować.'))return;
    wyslij('/kolor',{id:id,k:b.dataset.k});
  }else if(b.dataset.a=='znajdz'){
    wyslij('/znajdz',{id:id});
  }else if(b.dataset.a=='wezok'){
    wyslij('/wezok',{id:id});
  }else if(b.dataset.a=='dane'){
    otworzOkno(id,p);
  }
};

let edytowany=null;
const okno=document.getElementById('okno'),pImie=document.getElementById('pImie'),pMiejsce=document.getElementById('pMiejsce');
function otworzOkno(id,p){
  edytowany=id;
  document.getElementById('oknoTytul').textContent='Dane pacjenta '+id;
  pImie.value=p&&p.imie!='NN'?p.imie:'';
  pMiejsce.value=p?p.miejsce:'';
  okno.classList.add('widoczne');
  pImie.focus();
}
function zamknijOkno(){okno.classList.remove('widoczne')}
document.getElementById('anuluj').onclick=zamknijOkno;
document.getElementById('formDane').onsubmit=function(e){
  e.preventDefault();
  wyslij('/pacjent',{id:edytowany,imie:pImie.value,miejsce:pMiejsce.value});
  zamknijOkno();
};

function pobierz(){
  fetch('/dane').then(r=>r.json()).then(d=>{
    dane=d;rysuj();
    document.getElementById('stan').textContent='połączono · pacjentów: '+d.length+(audio?'':' · dźwięk wyłączony');
  }).catch(()=>{document.getElementById('stan').textContent='BRAK POŁĄCZENIA Z BRAMKĄ'});
}

setInterval(pobierz,1500);
setInterval(()=>{
  licznik++;
  if(dane.some(alarm1))pisk(880,300,0.6);
  else if(licznik%4==0&&dane.some(p=>p.alarm==3&&p.kolor!='K'&&!cisza(p)))pisk(440,120,0.15);
},1500);
pobierz();
</script></body></html>
)rawliteral";

// ---------- Pomocnicze ----------

// zwraca pole o numerze "numer" z linii "a;b;c" (liczac od 0); "" gdy nie ma
static String pole(const String& linia, int numer) {
  int start = 0;
  for (int i = 0; i < numer; i++) {
    start = linia.indexOf(';', start);
    if (start < 0) return "";
    start++;
  }
  int koniec = linia.indexOf(';', start);
  if (koniec < 0) koniec = linia.length();
  return linia.substring(start, koniec);
}

static int liczbaPol(const String& linia) {
  int ile = 1;
  for (unsigned int i = 0; i < linia.length(); i++) {
    if (linia[i] == ';') ile++;
  }
  return ile;
}

// "-" w wiadomosci = brak odczytu = -1 w kodzie
static int liczbaLubBrak(const String& tekst) {
  if (tekst.length() == 0 || tekst == "-") return -1;
  return tekst.toInt();
}

static Pacjent* znajdzPacjenta(const String& id) {
  for (int i = 0; i < liczbaPacjentow; i++) {
    if (pacjenci[i].id == id) return &pacjenci[i];
  }
  return nullptr;
}

static Pacjent* znajdzLubDodajPacjenta(const String& id) {
  Pacjent* p = znajdzPacjenta(id);
  if (p != nullptr) return p;
  if (liczbaPacjentow >= MAKS_PACJENTOW) return nullptr;
  pacjenci[liczbaPacjentow].id = id;
  return &pacjenci[liczbaPacjentow++];
}

// tekst od lekarza nie moze zepsuc wiadomosci LoRa: bez ';' i nowych linii
static String oczyscTekst(String tekst) {
  tekst.replace(";", ",");
  tekst.replace("\n", " ");
  tekst.replace("\r", " ");
  tekst.trim();
  if (tekst.length() > MAKS_DLUGOSC_TEKSTU) tekst = tekst.substring(0, MAKS_DLUGOSC_TEKSTU);
  return tekst;
}

// tekst do JSON w cudzyslowach, z ucieczka znakow specjalnych
static String jsonTekst(const String& tekst) {
  String wynik = "\"";
  for (unsigned int i = 0; i < tekst.length(); i++) {
    char c = tekst[i];
    if (c == '"' || c == '\\') { wynik += '\\'; wynik += c; }
    else if ((unsigned char)c >= 0x20) wynik += c;
  }
  return wynik + "\"";
}

static bool dodajKomende(const String& komenda) {
  if (dlugoscKolejki >= MAKS_KOMEND) return false;
  kolejka[(poczatekKolejki + dlugoscKolejki) % MAKS_KOMEND] = komenda;
  dlugoscKolejki++;
  Serial.println("[strona] komenda do wyslania: " + komenda);
  return true;
}

// ---------- Odbior z LoRa ----------

static void zapiszPomiar(const String& linia, int rssi) {
  Pacjent* p = znajdzLubDodajPacjenta(pole(linia, 1));
  if (p == nullptr) {
    Serial.println("[strona] za duzo pacjentow, pomijam: " + linia);
    return;
  }
  p->nr = liczbaLubBrak(pole(linia, 2));
  p->tetno = liczbaLubBrak(pole(linia, 3));
  p->spo2 = liczbaLubBrak(pole(linia, 4));
  String temp = pole(linia, 5);
  p->temperatura = (temp == "-" || temp.length() == 0) ? NAN : temp.toFloat();
  p->wynik = liczbaLubBrak(pole(linia, 6));
  p->kodAlarmu = liczbaLubBrak(pole(linia, 7));
  if (p->kodAlarmu < 0) p->kodAlarmu = 0;
  if (p->kodAlarmu != KOD_WEZWANIE && p->kodAlarmu != KOD_SOS) p->wezwaniePrzyjete = false;
  p->bateria = liczbaLubBrak(pole(linia, 8));

  String sprawdzil = pole(linia, 9);
  if (sprawdzil != "-" && sprawdzil != p->sprawdzil) {
    p->sprawdzonyKiedy = millis();
    p->szukany = false;
  }
  p->sprawdzil = sprawdzil;

  p->ostatniaWiadomosc = millis();
  p->rssi = rssi;
}

// potwierdzenie z zawieszki, np. "TRI;P3;OK;KOLOR" (do uzgodnienia z O2)
static void zapiszPotwierdzenie(const String& linia) {
  Pacjent* p = znajdzPacjenta(pole(linia, 1));
  if (p == nullptr) return;
  String co = pole(linia, 3);
  if (co == "KOLOR") p->kolorPotwierdzony = true;
  if (co == "DANE") p->danePotwierdzone = true;
}

void stronaOdebrano(const String& liniaSurowa, int rssi) {
  String linia = liniaSurowa;
  linia.trim();
  if (!linia.startsWith("TRI;")) {
    Serial.println("[strona] pomijam (brak TRI;): " + linia);   // inne druzyny
    return;
  }

  if (pole(linia, 2) == "OK") {
    zapiszPotwierdzenie(linia);
    Serial.println("[strona] potwierdzenie: " + linia);
  } else if (liczbaPol(linia) == POLA_POMIARU) {
    zapiszPomiar(linia, rssi);
    Serial.println("[strona] pomiar zapisany: " + linia + " (pacjentow: " + String(liczbaPacjentow) + ")");
  } else {
    Serial.println("[strona] pomijam (zla liczba pol): " + linia);
  }
}

// ---------- Kolejka komend dla O2 ----------

bool stronaJestKomenda() {
  return dlugoscKolejki > 0;
}

String stronaPobierzKomende() {
  if (dlugoscKolejki == 0) return "";
  String komenda = kolejka[poczatekKolejki];
  poczatekKolejki = (poczatekKolejki + 1) % MAKS_KOMEND;
  dlugoscKolejki--;
  return komenda;
}

// ---------- Stan pacjentow dla OLED-a ----------

static bool brakSygnalu(const Pacjent& p) {
  return millis() - p.ostatniaWiadomosc > CISZA_MS;
}

static bool maWezwanie(const Pacjent& p) {
  return p.kodAlarmu == KOD_WEZWANIE || p.kodAlarmu == KOD_SOS;
}

static bool maAlarm(const Pacjent& p) {
  if (brakSygnalu(p)) return false;
  if (maWezwanie(p)) return !p.wezwaniePrzyjete;
  return p.kodAlarmu == 1 && p.kolor != 'K';
}

static bool maZlyCzujnik(const Pacjent& p) {
  return p.kodAlarmu == 3 && p.kolor != 'K' && !brakSygnalu(p);
}

// zwraca numery pacjentow spelniajacych warunek, np. "P4 P7"
static String listaPacjentow(bool (*warunek)(const Pacjent&)) {
  String lista = "";
  for (int i = 0; i < liczbaPacjentow; i++) {
    if (!warunek(pacjenci[i])) continue;
    if (lista.length() > 0) lista += " ";
    lista += pacjenci[i].id;
  }
  return lista;
}

int stronaLiczbaPacjentow() { return liczbaPacjentow; }
String stronaAlarmy() { return listaPacjentow(maAlarm); }
String stronaPoprawCzujnik() { return listaPacjentow(maZlyCzujnik); }
String stronaBrakSygnalu() { return listaPacjentow(brakSygnalu); }

// ta sama kolejnosc co na tablecie: alarmy na gorze, potem wg wyniku, czarni na dole
static int priorytet(const Pacjent& p) {
  if (p.kodAlarmu == KOD_SOS && maAlarm(p)) return 2000;
  if (p.kolor == 'K' && !maWezwanie(p)) return -100;
  return (maAlarm(p) ? 1000 : 0) + p.wynik;
}

bool stronaPacjentWgPilnosci(int pozycja, PacjentWidok& widok) {
  if (pozycja < 0 || pozycja >= liczbaPacjentow) return false;

  // sortowanie przez wstawianie numerow pacjentow (przy rownym priorytecie: kolejnosc zgloszenia)
  int kolejnosc[MAKS_PACJENTOW];
  for (int i = 0; i < liczbaPacjentow; i++) {
    int j = i;
    while (j > 0 && priorytet(pacjenci[kolejnosc[j - 1]]) < priorytet(pacjenci[i])) {
      kolejnosc[j] = kolejnosc[j - 1];
      j--;
    }
    kolejnosc[j] = i;
  }

  const Pacjent& p = pacjenci[kolejnosc[pozycja]];
  unsigned long teraz = millis();
  widok.id = p.id;
  widok.imie = p.imie;
  widok.miejsce = p.miejsce;
  widok.sprawdzil = p.sprawdzil;
  widok.tetno = p.tetno;
  widok.spo2 = p.spo2;
  widok.temperatura = p.temperatura;
  widok.wynik = p.wynik;
  widok.kodAlarmu = p.kodAlarmu;
  widok.bateria = p.bateria;
  widok.kolor = p.kolor;
  widok.alarm = maAlarm(p);
  widok.brakSygnalu = brakSygnalu(p);
  widok.sekundOdSygnalu = (teraz - p.ostatniaWiadomosc) / 1000;
  widok.sekundOdSprawdzenia = p.sprawdzonyKiedy == 0 ? -1 : (long)((teraz - p.sprawdzonyKiedy) / 1000);
  return true;
}

// ---------- Obsluga zapytan z tabletu ----------

static void wyslijStrone() {
  serwer.send_P(200, "text/html; charset=utf-8", STRONA_HTML);
}

static void wyslijDane() {
  unsigned long teraz = millis();
  String json = "[";
  for (int i = 0; i < liczbaPacjentow; i++) {
    Pacjent& p = pacjenci[i];
    if (i > 0) json += ",";
    json += "{\"id\":" + jsonTekst(p.id);
    json += ",\"nr\":" + String(p.nr);
    json += ",\"tetno\":" + String(p.tetno);
    json += ",\"spo2\":" + String(p.spo2);
    json += ",\"temp\":" + (isnan(p.temperatura) ? String("null") : String(p.temperatura, 1));
    json += ",\"wynik\":" + String(p.wynik);
    json += ",\"alarm\":" + String(p.kodAlarmu);
    json += ",\"bateria\":" + String(p.bateria);
    json += ",\"sprawdzil\":" + jsonTekst(p.sprawdzil);
    json += ",\"sprawdzonySek\":" + (p.sprawdzonyKiedy == 0 ? String("null") : String((teraz - p.sprawdzonyKiedy) / 1000));
    json += ",\"ciszaSek\":" + String((teraz - p.ostatniaWiadomosc) / 1000);
    json += ",\"rssi\":" + String(p.rssi);
    json += ",\"kolor\":\"" + String(p.kolor) + "\"";
    json += ",\"kolorPotw\":" + String(p.kolorPotwierdzony ? "true" : "false");
    json += ",\"imie\":" + jsonTekst(p.imie);
    json += ",\"miejsce\":" + jsonTekst(p.miejsce);
    json += ",\"danePotw\":" + String(p.danePotwierdzone ? "true" : "false");
    json += ",\"szukany\":" + String(p.szukany ? "true" : "false");
    json += ",\"wezPrzyj\":" + String(p.wezwaniePrzyjete ? "true" : "false");
    json += "}";
  }
  json += "]";
  serwer.send(200, "application/json", json);
}

// wspolny poczatek akcji: sprawdza, czy pacjent istnieje; przy bledzie odpowiada sama
static Pacjent* pacjentZZapytania() {
  Pacjent* p = znajdzPacjenta(serwer.arg("id"));
  if (p == nullptr) serwer.send(404, "text/plain", "nieznany pacjent");
  return p;
}

static void ustawKolor() {
  Pacjent* p = pacjentZZapytania();
  if (p == nullptr) return;
  String k = serwer.arg("k");
  if (k != "G" && k != "Y" && k != "R" && k != "K") {
    serwer.send(400, "text/plain", "zly kolor");
    return;
  }
  if (!dodajKomende("TRI;" + p->id + ";KOLOR;" + k)) {
    serwer.send(503, "text/plain", "kolejka pelna, sprobuj za chwile");
    return;
  }
  p->kolor = k[0];
  p->kolorPotwierdzony = false;
  serwer.send(200, "text/plain", "ok");
}

static void ustawDanePacjenta() {
  Pacjent* p = pacjentZZapytania();
  if (p == nullptr) return;
  String imie = oczyscTekst(serwer.arg("imie"));
  String miejsce = oczyscTekst(serwer.arg("miejsce"));
  if (imie.length() == 0) imie = "NN";
  if (!dodajKomende("TRI;" + p->id + ";DANE;" + imie + ";" + miejsce)) {
    serwer.send(503, "text/plain", "kolejka pelna, sprobuj za chwile");
    return;
  }
  p->imie = imie;
  p->miejsce = miejsce;
  p->danePotwierdzone = false;
  serwer.send(200, "text/plain", "ok");
}

static void znajdz() {
  Pacjent* p = pacjentZZapytania();
  if (p == nullptr) return;
  if (!dodajKomende("TRI;" + p->id + ";ZNAJDZ")) {
    serwer.send(503, "text/plain", "kolejka pelna, sprobuj za chwile");
    return;
  }
  p->szukany = true;
  serwer.send(200, "text/plain", "ok");
}

static void przyjmijWezwanie() {
  Pacjent* p = pacjentZZapytania();
  if (p == nullptr) return;
  if (!dodajKomende("TRI;" + p->id + ";WEZOK")) {
    serwer.send(503, "text/plain", "kolejka pelna, sprobuj za chwile");
    return;
  }
  p->wezwaniePrzyjete = true;
  serwer.send(200, "text/plain", "ok");
}

// ---------- Start i petla ----------

void stronaSetup() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(NAZWA_WIFI, HASLO_WIFI);
  Serial.print("[strona] Wi-Fi ");
  Serial.print(NAZWA_WIFI);
  Serial.print(" gotowe, otworz http://");
  Serial.println(WiFi.softAPIP());

  serwer.on("/", HTTP_GET, wyslijStrone);
  serwer.on("/dane", HTTP_GET, wyslijDane);
  serwer.on("/kolor", HTTP_POST, ustawKolor);
  serwer.on("/pacjent", HTTP_POST, ustawDanePacjenta);
  serwer.on("/znajdz", HTTP_POST, znajdz);
  serwer.on("/wezok", HTTP_POST, przyjmijWezwanie);
  serwer.onNotFound([]() { serwer.send(404, "text/plain", "nie ma takiej strony"); });
  serwer.begin();
}

// test bez LoRa: linie wpisane w Serial Monitorze udaja wiadomosci z zawieszki
static void czytajSerialTestowy() {
  static String bufor;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      stronaOdebrano(bufor, 0);
      bufor = "";
    } else if (bufor.length() < 120) {
      bufor += c;
    }
  }
}

void stronaObsluga() {
  serwer.handleClient();
  czytajSerialTestowy();
}

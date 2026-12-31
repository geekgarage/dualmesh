# DualMesh – én håndholdt, begge mesh-net

[English](README.md) | **Dansk**

[![Seneste udgivelse](https://img.shields.io/github/v/release/geekgarage/dualmesh?label=udgivelse)](https://github.com/geekgarage/dualmesh/releases/latest)
[![Licens: MIT](https://img.shields.io/badge/licens-MIT-green)](LICENSE)

![DualMesh](assets/social/dualmesh-social-da.png)

**DualMesh gør en LilyGo T-Deck Plus til en selvstændig off-grid-kommunikator, der taler
MeshCore *og* Meshtastic på samme tid** – med rigtigt tastatur, offline-kort og GPS, og uden at du
skal have en telefon med.

**[Installér i browseren](https://geekgarage.github.io/dualmesh/flash/?lang=da)** ·
[Hent](https://github.com/geekgarage/dualmesh/releases/latest) ·
[Meld en fejl](https://geekgarage.github.io/dualmesh/rapport/?lang=da) ·
[Introduktion på bloggen](https://geekgarage.dk/dualmesh#dansk) ·
[Støt projektet](#støt-projektet)

## Skærmbilleder

Gengivet fra firmwarens brugerflade med eksempeldata i T-Deckens skærmopløsning på 320 × 240 pixel.

![Kanaler](assets/screenshots/channels.png) ![Kanalchat](assets/screenshots/chat.png)

![Kontakter](assets/screenshots/contacts.png) ![Indstillinger](assets/screenshots/settings.png)

## Hvorfor DualMesh?

MeshCore og Meshtastic er de to store LoRa-mesh-net, men de kan ikke tale sammen. Normalt vælger
man ét, bærer rundt på to radioer eller flasher enheden om for at skifte. DualMesh fjerner det valg.

- **Begge net på én radio.** En scheduler skifter den ene SX1262 mellem MeshCore og Meshtastic på
  få millisekunder, så du kan skrive med folk på begge net fra én enhed.
- **Ingen telefon nødvendig.** Læs og skriv beskeder, se kontakter og kanaler, og se, hvor folk er
  på kortet – alt sammen med T-Deck'ens eget tastatur, trackball og touchskærm. Vil du alligevel
  bruge telefonen? Den officielle MeshCore-app eller Meshtastic-app forbinder over Bluetooth.
- **Bygget til at være ude.** Offline-kort over hele lande, GPS-spor, der kan gemmes som GPX, delte
  lokationer, geocaching og en SOS, der alarmerer begge net på én gang.
- **Privat som standard.** Din position sendes aldrig, medmindre du slår det til, telemetri-svar er
  slået fra, og nøgler, koder og identiteter er krypteret på SD-kortet.
- **Nem at installere og holde opdateret.** Installér fra browseren på et minut, og opdatér
  derefter over WiFi fra menuen. Ingen byggeværktøjer, ingen kommandolinje.
- **Open source.** MIT-licens, skrevet fra bunden; Meshtastic-delen er en clean room-implementering
  ud fra den offentlige protokoldokumentation.

## Funktioner i overblik

| | |
| --- | --- |
| **Beskeder** | MeshCore-kanaler, DM'er med leveringskvittering, adverts og kontakter · Meshtastic-kanaler, krypterede (PKI) DM'er med ACK, signerede beskeder · @-omtaler, emoji-vælger, kladder · beskedhistorik pr. samtale på SD-kortet |
| **Kort og GPS** | Offline-rasterkort (hent Danmark over WiFi, eller lav dine egne) · din position og andre noder på kortet · spor (CSV/GPX) · del en lokation i enhver chat · Meshtastic-waypoints · geocaching fra GPX-filer eller Opencaching |
| **Sikkerhed** | SOS: hold trackballen i 5 s for at sende din position på begge net, til du stopper den · deling af position er slået fra som standard, pr. net, med en "omtrent"-mulighed (≈ 1 km) |
| **Forbindelser** | MeshCore-appen og Meshtastic-appen over Bluetooth · WiFi med NTP-tid · MQTT-bro (også TLS) til din egen broker, fx til Home Assistant eller Node-RED · Meshtastic-videresendelse (valgfri) |
| **Enheden** | Engelsk og dansk brugerflade (flere sprog kan tilføjes) · tastaturlayouts med specialtegn (å, ä, ñ …) · dæmpning af skærmen, strømspar for CPU og GPS · SD-kryptering · eksport/import af profil · SD-kortet som USB-drev |
| **Opdateringer** | Installér fra browseren · opdatering over WiFi fra GitHub · tastaturlayouts, sprog og kortpakker kan hentes · virker med launchere |

**Godt at vide**
- Én radio betyder tidsdeling: mens den lytter på det ene net, kan den ikke høre det andet, så en
  lille del af pakkerne kan gå tabt i forhold til en enhed med kun ét net. Scheduleren er indstillet
  til at holde det lavt (simuleret 2–10 % ved moderat trafik).
- Hardware: LilyGo **T-Deck Plus** (ESP32-S3 med SX1262 og GPS). Montér altid en antenne, før
  radioen bruges.
- DualMesh er kompatibel med MeshCore og Meshtastic, men har ingen tilknytning til projekterne.
- Nogle funktioner mangler stadig at blive afprøvet i felten (fx Meshtastic-videresendelse med tre
  eller flere noder); se statustabellen nedenfor.

## Status

| Område | Status |
| --- | --- |
| Radio og scheduler (CAD, selvkalibrering, LBT, fælles 10 % duty cycle) | Kører på hardware |
| MeshCore: adverts, kontakter, kanaler, DM'er, telemetri | Modtagelse og afsendelse afprøvet i felten |
| Meshtastic: kanaler, NodeInfo, Position, PKI-DM'er, XEdDSA, telemetri, traceroute, waypoints | Afprøvet mod Meshtastic 2.8.2; videresendelse mangler test med 3 noder |
| Brugerflade (LVGL), dansk og engelsk | Alt tegnes med LVGL; sprog vælges i Indst. > System |
| MeshCore-appen og Meshtastic-appen over Bluetooth | Virker (én app ad gangen, parring med PIN) |
| WiFi, NTP, GPS, SOS, SD-kryptering, profil-eksport/-import | Virker |
| MQTT-bro (også TLS) | Afprøvet begge veje |
| Kort (offline), spor, delte lokationer, geocaching | Virker; kortpakker kan hentes over WiFi |
| Firmwareopdatering (OTA), layouts og sprog fra GitHub | Udgivelser bygges af GitHub Actions |

Den fulde kravspecifikation står i `docs/spec.md`, og den detaljerede status i `DEVELOPMENT.md`.

## Hardware

LilyGo T-Deck Plus: ESP32-S3 (16 MB flash, 8 MB PSRAM), SX1262, ST7789 320×240 med touch,
tastatur, trackball, microSD og u-blox GPS. Radio, skærm og SD-kort deler én SPI-bus;
firmwaren sender til skærmen og SD-kortet i små bidder, så radioen aldrig venter længe.

**Send aldrig med radioen uden antenne monteret.** Overhold regionens effektgrænse og duty
cycle (fx EU 869,4–869,65 MHz: 10 %, 27 dBm); firmwaren håndhæver selv 10 %.

## Installér

Ingen byggeværktøjer nødvendige:

- **I browseren:** åbn [flash-siden](https://geekgarage.github.io/dualmesh/flash/?lang=da) i Chrome
  eller Edge, forbind T-Deck Plus med USB, og tryk *Installér DualMesh*.
- **Opdatér:** Indst. > System > *Opdatér firmware* installerer den nyeste udgivelse over WiFi
  (SHA-256 tjekkes, før den nye firmware vælges). Under en launcher gemmes firmwaren i stedet i
  `/dualmesh/firmware/` på SD-kortet, så launcheren kan installere den.
- **Launcher eller esptool:** hent filerne fra den
  [seneste udgivelse](https://github.com/geekgarage/dualmesh/releases/latest); udgivelsesnoterne har
  esptool-kommandoen.

Over WiFi kan T-Deck'en også hente tastaturlayouts (Indst. > Tastatur og trackball > *Hent layouts*),
sprog (Indst. > System > *Hent sprog*) og kortpakker (Indst. > Kort > *Hent kortpakker*; Danmark fylder
1,58 GB, så brug WiFi frem for mobildata). En afbrudt korthentning fortsætter, hvor den slap.

## Byg og flash

Kræver PlatformIO (env `tdeck_plus`, Arduino-framework med ESP-IDF-drivere).

```bash
pio run -e tdeck_plus                 # byg
pio run -e tdeck_plus -t upload       # flash (T-Deck i USB)
pio device monitor -e tdeck_plus      # seriel log, 115200
```

Fejler upload: hold trackballen nede, tryk reset, slip trackballen (boot-tilstand), og prøv
igen. At åbne COM-porten genstarter T-Deck'en.

**Udgivelser:** hæv `DM_FW_VERSION` i `src/version.h`, commit, og push et tag med samme version
(`git tag v0.1.1 && git push origin v0.1.1`). GitHub Actions (`.github/workflows/release.yml`) bygger
firmwaren, laver udgivelsen med `tools/release.py` og lægger den nye firmware på flash-siden.
Kortpakker ligger i egne udgivelser (`kort-N`, oprettet med `--latest=false`) og står i
`maps/index.txt`.

## Brug

- **Faner:** Kanal | Kontakt | Kort | Indst. Markøren starter i listen: op over øverste række går til
  fanelinjen, hvor venstre/højre vælger fane og ned/klik går ind. I listen åbner højre/klik/Enter
  (en kanal eller kontakt åbner Chat); venstre eller Backspace går tilbage. Tryk på skærmen
  virker også.
- **Chat:** begynd bare at skrive, Enter sender. Går du tilbage med tekst i feltet, gemmes den
  som kladde til samtalen. Dine beskeder står til højre i grønt, andres
  til venstre med afsenderen i kontaktens farve. DM'er vises som bobler. Tryk på en andens
  besked i en kanal for at nævne afsenderen (@-omtale).
- **Hurtigsvar og levering:** chattens tandhjulsmenu starter med tre hurtigsvar (OK, På vej,
  Hvor?; dine egne under Indst. > Beskeder), som sendes straks. DM'er viser *sendt*, *leveret*
  eller *FEJL*; en Meshtastic-DM, som en anden node blev hørt videresende, men uden kvittering,
  viser *sendt til nettet*. En MeshCore-DM uden kvittering får et hint, og tandhjulsmenuen har
  *Send advert*, så den anden node kan tilføje dig.
- **Emojis:** tryk på 😀 foran indtastningen eller på Mic-tasten; vælg med trackball eller
  tryk. Farve-emojis vises også i modtagne beskeder.
- **Specialtegn:** de følger skærmsproget. På dansk skriver du `a` og vælger å eller æ i bjælken
  med trackballen; på engelsk kommer der ingen bjælke. Et andet sprogs tegn kan tilføjes under
  Indst. > Tastatur > *Ekstra tegn* (fx `de`, `latin`). **Alt + bogstav** giver et symbol på alle
  sprog: Alt+E €, Alt+L £, Alt+Y ¥, Alt+C ©, Alt+R ®, Alt+T ™, Alt+D °, Alt+S §, Alt+M µ,
  Alt+X ×, Alt+P ±; flere i bjælken (et ældre tastatur uden Alt viser dem i bogstavets bjælke). Layouts ligger i `keyboards/`.
- **Kort:** offline-kort fra SD-kortet (se "Kort" nedenfor). Kuglen eller fingeren flytter
  kortet; klik på kuglen centrerer og følger din GPS-position. `o` (+) zoomer ind og `i` (-)
  ud, eller brug knapperne til højre. Når kortet ikke følger dig, viser et tyndt rødt sigtekorn
  punktet, og koordinaterne står øverst. Enter eller ≡ åbner kortets menu.
- **Kortets menu:** del sigtekornets punkt (eller din position) i en kanal eller DM, gem det som
  prik på kortet, send det som Meshtastic-waypoint, optag spor, se gemte spor (`s`),
  geocaches (`g`) og kortpakker (`k`).
- **Delte lokationer:** en lokation sendes som tekst ("📍 55.67567, 12.56756"), så den virker på
  begge net og i alle apps. Tryk på en modtaget lokation i chatten for at se eller gemme den på
  kortet. Chattens tandhjulsmenu har "Del min position".
- **Meshtastic-waypoints:** waypoints fra andre på dine kanaler bliver magenta prikker; dine egne
  sendes på "Kanal for data" (Indst. > Meshtastic).
- **Spor:** "Start spor" i kortets menu gemmer, hvor du har været (rød linje), også hen over
  en genstart. "Gemte spor" viser et spor på kortet eller sletter det. Filerne er CSV og GPX.
- **Geocaching:** caches fra GPX-filer (Pocket Query fra geocaching.com, opencaching.de) eller
  hentet fra Opencaching over WiFi (`o` i listen, kræver din egen gratis API-nøgle). Listen viser
  de nærmeste med afstand og retning; detaljer, hint, "Navigér hertil" (stiplet linje og afstand
  på kortet), fundet/ikke fundet og "Slet fra listen". `e` laver field notes
  (`geocache_visits.txt`) til upload.
- **Familie** (Indst. > Familie), over en privat kanal, der findes på begge net med samme navn:
  *Følg mig* deler din position hvert 15.-300. sekund i en fastsat tid; *Barn* sender den hele tiden
  (med en barne-PIN er Familie-indstillingerne, GPS, nettene og Nulstil låst); *Forælder* holder øje
  med børnene (valgt i *Familiestatus*) og giver alarm på skærmen og i højttaleren, når et er længere
  væk end den valgte afstand eller ikke er hørt i nogle minutter. *Test alarm* afspiller den. En
  hjælp, ikke en erstatning for opsyn: radiorækkevidde og GPS indendørs kan svigte.
- **SOS:** hold trackball-klik i 5 s (eller Indst. > Status > SOS) og bekræft med Enter. Sender position på begge net, til
  den stoppes igen. Ikke en erstatning for 112.
- **Indstillinger:** alt i Indst., grupperet pr. ting (WiFi, Bluetooth, GPS, Kort, MeshCore,
  Meshtastic, MQTT, Skærm …). Ændringer gælder efter **Gem**.
- **Sprog:** engelsk som standard; dansk vælges under Settings > System > "Language" (hedder "Sprog" på dansk).
  Flere sprog kan lægges på SD-kortet som `/dualmesh/lang/<id>.txt` (samme format som
  `lang/en.txt`).
- **Privatliv:** egen position deles aldrig, medmindre det er slået til (pr. net), og
  telemetri-svar er slået fra som standard.

## Tekstkommandoer

Der er tre steder, man kan styre T-Deck'en med tekst. Alle andre funktioner ligger i menuerne.

### Seriel monitor (USB, 115200 baud)

`pio device monitor -e tdeck_plus` eller et andet terminalprogram. Bemærk: at åbne porten
genstarter T-Deck'en. Ét tegn = én kommando; kommandoer med tekst afsluttes med Enter, og en
tom linje fortryder. I kode-tilstand (SD-kryptering) virker kun `s`, `p` og `h`, indtil koden
er skrevet på T-Deck'en.

| Tast | Gør |
| --- | --- |
| `h` | Hjælp: viser alle taster |
| `s` / `p` | Statistik nu / radioplanen |
| `l` | Alle regioner og presets (Meshtastic og MeshCore) |
| `m` | MeshCore-status (node, kontakter, beskeder) |
| `k` | Vores Meshtastic-kanaler |
| `a` | Send en MeshCore-advert |
| `c` + tekst | Skriv til MeshCore #Public |
| `C` + `mc,navn,nøgle` / `mt,navn,psk` | Tilføj en kanal (nøgle i base64; tom = ny/standard) |
| `N` + navn | Skift nodenavn (og send en advert) |
| `=` + `nøgle=værdi` | Sæt en indstilling som i menuen. Radioindstillinger kræver genstart bagefter |
| `T` | Testbesked til/fra i den sidst valgte samtale (kun DM eller privat kanal) |
| `J` | List de gemte spor |
| `G` | Test hentning fra GitHub (tastaturkatalog og seneste `version.txt`) |
| `W` / `w` | Send / slet et testwaypoint (kun på kanalen DMtest) |
| `I` | Rapport-hoved: version, opstartsårsag og seneste nedbrud |
| `d` / `D` | Send de 3 nyeste / alle SD-logs over USB (`tools/fetch_logs.py`) |
| `L` | Skriv loggen til SD nu |
| `M` / `P` / `X` | Selvtest: beskedlager / profil-eksport / Meshtastic |
| `R` + `YES` | Nulstil DualMesh (sletter kun `/dualmesh/` på SD-kortet) |
| `U` + `STORAGE` | Genstart med SD-kortet som USB-drev (se "SD-kort") |
| `F` + `FORMAT` | Formatér SD-kortet (sletter alt på kortet) |

### MeshCore-appen (Bluetooth, appens kommandolinje)

Virker, når T-Deck'en er parret med appen (Indst. > Bluetooth, App = MeshCore). Svarene følger
MeshCores egen companion-firmware, så appens WiFi-skærm virker.

| Kommando | Gør |
| --- | --- |
| `get name` / `board` / `ver` / `clock` | Nodenavn / enhed / firmwareversion / ur |
| `reboot` | Genstart |
| `get wifi.status` / `get wifi.ip` | Forbundet eller ej / IP-adresse |
| `get wifi.enabled` / `set wifi.enabled 0\|1` | WiFi fra/til |
| `get wifi.ssid` / `set wifi.ssid <navn>` | Netværket (sæt koden bagefter) |
| `get wifi.pwd` / `set wifi.pwd <kode>` | Læs koden / sæt koden, forbind og husk nettet |
| `set wifi.clear` | Glem alle gemte WiFi-net |

Andre kommandoer svarer "Unknown command" som i MeshCore. Koder skrives aldrig i loggen.

### MQTT-broen

Slås til under Indst. > MQTT. `<rod>` er Emne-rod (standard `dualmesh/<3 byte af MAC>`),
`<net>` er `meshcore` eller `meshtastic`, og kanalnavne URL-kodes (`#test` = `%23test`).

| Emne | Retning | Indhold |
| --- | --- | --- |
| `<rod>/rx/<net>/chan/<kanal>` | ud | Modtaget kanalbesked (JSON med afsender, tekst, hop, tid, rssi, snr) |
| `<rod>/rx/<net>/dm/<afsender>` | ud | Modtaget DM (MeshCore: nøglens første 6 byte i hex, Meshtastic: `!nodeid`) |
| `<rod>/tx/<net>/chan/<kanal>` | ind | Send tekst på kanalen (kun med "Må sende fra MQTT"; ren tekst eller `{"text":"..."}`) |
| `<rod>/tx/<net>/dm/<modtager>` | ind | Send DM (navn, nøglepræfiks i hex eller `!nodeid`) |
| `<rod>/result` | ud | Svar på hver tx: sendt eller afvist med årsag |
| `<rod>/status` | ud | Status (retained, med `batt_v` og `batt_pct`, 101 = ekstern strøm); `{"online":false}`, når T-Deck'en forsvinder |

Beskeder, der modtages, før broen er forbundet (fx lige efter opstart), gemmes (højst 16) og
sendes, når forbindelsen er oppe. Afsendelse fra MQTT er højst én besked pr. 10 s, og radioens
fælles 10 %-grænse gælder.

## SD-kort

Alle DualMesh-filer ligger i `/dualmesh/` på kortet: `settings.ini`, beskeder pr. samtale,
kontakter, kanaler, logfiler og eksporterede profiler. Uden SD-kort virker alt, blot uden at
gemme. Intern NVS bruges kun af ESP-IDF selv (Bluetooth-parring, WiFi-kalibrering).

**SD-kortet som USB-drev:** Indst. > System > "SD som USB-drev" (klik to gange) eller monitor
`U` + `STORAGE`. T-Deck'en genstarter uden radio og net, og kortet vises som et drev på PC'en, så
filer kan lægges på uden at tage kortet ud (fx `/dualmesh/mqtt_ca.pem` eller `presets.txt`).
Skub drevet ud på PC'en, så genstarter T-Deck'en normalt (trackball-klik virker også, men skub
ud først, ellers kan filer gå tabt). Den serielle port er væk, mens drevet er tilsluttet.

**Kort, spor og geocaches på kortet:**

| Mappe/fil | Indhold |
| --- | --- |
| `/dualmesh/maps/*.pmtiles` | Kortpakker (rasterfliser), lavet med `tools/maps/make_map.py` |
| `/dualmesh/maps/points.txt` | Gemte prikker og Meshtastic-waypoints |
| `/dualmesh/tracks/` | Spor som `.csv` (under optagelse) og `.gpx` |
| `/dualmesh/caches/*.gpx` | Geocaches (egne GPX-filer og `opencaching.gpx`) |
| `/dualmesh/caches/found.txt` | Fundet/ikke fundet/slettet; `geocache_visits.txt` = field notes |

En kortpakke laves på en PC ud fra OpenStreetMap-data (Protomaps-builds, kun de byte der skal
bruges), fx:

```bash
python tools/maps/make_map.py --bbox 8.0,54.5,15.25,57.8 --zoom 0-15 --name Danmark --cache cache_dk
```

Danmark i zoom 0-15 fylder ca. 1,65 GB (hold pakker under 2 GB). Læg den på med USB-drevet.

**Nye MeshCore-presets uden ny firmware:** læg en tekstfil `/dualmesh/meshcore/presets.txt` på
kortet med én preset pr. linje (`#` = kommentar):

```
# titel;frekvens_hz;bw_hz;sf;cr[;path_hash_size[;forældet 0/1]]
Mit område;869618000;62500;8;8;2
```

Samme titel som en indbygget preset erstatter den; nye titler kommer nederst i listen under
Indst. > MeshCore > Preset. Filen læses ved opstart (`[RADIO] presets.txt: …` i loggen; højst 32
linjer og 8 KB). Ugyldige linjer springes over.

## Kryptering

### Hemmelige filer på SD-kortet

Disse filer krypteres med **AES-256-GCM** (krypteret og beskyttet mod ændringer):

| Fil | Indhold |
| --- | --- |
| `meshcore/identity.txt` | MeshCore-identiteten (den private nøgle) |
| `meshcore/channels.txt` | MeshCore-kanalernes nøgler |
| `meshtastic/channels.txt` | Meshtastic-kanalernes nøgler (PSK) |
| `wifi.txt` | Gemte WiFi-net og deres koder |
| `mqtt.txt` | Koden til MQTT-brokeren |
| `ble.txt` | Bluetooth-PIN'en til parring med MeshCore-appen |

Nøglen vælges under **Indst. → System → SD-kryptering**:

| Tilstand | Nøglen kommer fra | Beskytter mod |
| --- | --- | --- |
| **fra** | – (almindelig tekst) | Intet |
| **chip-ID** (standard) | Chippens unikke ID og MAC-adresse (SHA-256) | Et tabt eller kopieret SD-kort. Ikke mod den, der har selve T-Deck'en |
| **kode** | En kode, du skriver ved hver opstart (PBKDF2-HMAC-SHA256, 30.000 runder, tilfældig salt) | Både et tabt kort og en tabt T-Deck. Indtil koden er skrevet, starter MeshCore, kanaler, WiFi og Bluetooth ikke, og USB-monitoren kan kun vise statistik |
| **eFuse** | En hemmelig nøgle brændt ind i chippen; firmwaren kan kun bruge den, ikke læse den (HMAC) | Et tabt kort; nøglen kan ikke kopieres ud af chippen. At brænde en ny nøgle er **uomvendeligt** og kræver, at du skriver BRUG EFUSE |

- Ingen nøgle gemmes på SD-kortet eller i den interne NVS. `crypto.txt` indeholder kun salt
  og et kontroltal til kode-tilstanden.
- Skifter du tilstand, læses alle hemmelige filer med den gamle nøgle og skrives med den nye.
- En fil, der ikke kan dekrypteres (forkert kode, andet kort eller anden T-Deck), bliver
  **aldrig overskrevet**. MeshCore kører så med en midlertidig identitet, indtil problemet er
  løst.
- Gamle ukrypterede filer krypteres automatisk ved opstart, og den gamle udgave af en
  hemmelig fil overskrives med nuller, før den slettes. SD-kortets egen slidudjævning kan dog
  have gemt en kopi et andet sted: har en hemmelighed ligget ukrypteret på kortet, er det
  sikreste at skifte den (ny identitet, nye koder).
- Koden er kun så stærk som den er lang: en angriber med SD-kortet kan prøve koder offline.
  Brug mindst 10–12 tegn.

**Ikke krypteret:** `settings.ini`, beskederne (`msgs/`), kontakter, kontaktfarver og
logfilerne. Logfilerne indeholder blandt andet GPS-positioner og modtagne beskeder, så pas
på, hvem der får et SD-kort med logs.

### Profil-eksport

**Indst. → Profil → Eksportér profil** samler identitet, navne, kanaler, kontakter og
WiFi-net i én fil (`/dualmesh/eksport/<navn>-<dato>.dmp`), krypteret med **AES-256-GCM** og
en adgangskode på mindst 6 tegn (nøglen afledes med PBKDF2-HMAC-SHA256, 30.000 runder og
tilfældig salt; ældre eksportfiler kan stadig importeres).
Filen kontrolleres, før den gamle enhed får en ny identitet. Ved import skrives indholdet
med den SD-kryptering, der er valgt på den nye enhed. Indstillingerne (`settings.ini`)
følger ikke med.

### Over radioen og Bluetooth

- **MeshCore:** kanalbeskeder er krypteret med kanalens nøgle; DM'er med en nøgle, som kun
  du og modtageren kender (ud fra jeres offentlige nøgler). #Public og #hashtag-kanaler har
  kendte nøgler og er reelt offentlige.
- **Meshtastic:** krypteret med kanalens PSK. Standardnøglen (`AQ==`, fx på LongFast) er
  offentlig, så alle kan læse med.
- **Bluetooth (MeshCore-appen):** forbindelsen kræver parring med en PIN-kode (Indst. →
  Bluetooth). PIN'en gemmes krypteret og vises kun på skærmen under Bluetooth-status.
  Appen kan læse WiFi-koderne, men kun når T-Deck'en er parret. Parringsnøglerne gemmer
  ESP-IDF i chippens interne NVS (ikke på SD-kortet).
- Koder og PIN skrives aldrig i loggen, og logfiler committes aldrig til git
  (`.gitignore`).

Logfiler (`/dualmesh/logs/NNNN.log`, én pr. opstart) kan hentes over USB:

```bash
python tools/fetch_logs.py COM5 logs/sd
```

## Fejlrapporter

Indst. > System > "Fejlrapport" viser en QR-kode, der åbner et udfyldt GitHub-issue med kun
version, opstartsårsag og nedbrudsadresser. Vil du vedlægge en log, så brug
[fejlrapport-siden](https://geekgarage.github.io/dualmesh/rapport/?lang=da): den henter loggen over
USB (Chrome/Edge) eller fra SD-kortet og fjerner navne, beskeder, positioner, nøgler og adresser
i din browser, før noget deles.

## Støt projektet

[![Hardware til udvikling af DualMesh](assets/social/dualmesh-gift-cover-3000x750.png)](https://www.amazon.de/registries/gl/guest-view/3R5NJ3G9ZLPTL)

DualMesh udvikles i fritiden, og hver enhed, firmwaren understøtter, skal først ligge på
skrivebordet: pinnene skal kortlægges, radioen måles og begge net testes på den. Har du lyst til at
hjælpe firmwaren ud på mere hardware, findes der en
**[ønskeliste på Amazon](https://www.amazon.de/registries/gl/guest-view/3R5NJ3G9ZLPTL)** med de
enheder og dele, udviklingen og testen har brug for som det næste.

Vil du hellere give et lille bidrag, kan det gøres på
**[Ko-fi](https://ko-fi.com/A7A32BIJ9D)** eller **[Buy Me a Coffee](https://buymeacoffee.com/geekgarage)**.
Det går til testhardware, antenner og tiden brugt på nye funktioner.

Alt går direkte til udvikling og test, og firmwaren forbliver gratis og open source uanset hvad. Test på din egen hardware, fejlrapporter, oversættelser og pull requests er lige så
velkomne.

## Mapper

| Mappe | Indhold |
| --- | --- |
| `src/main.cpp` | Opstart, radio-task, statistik og den serielle monitor |
| `src/hal/` | SX1262-driver (direkte registre) og GPS |
| `src/net/` | MeshCore-node, Meshtastic-node, beskedlager, WiFi, BLE, MQTT, Opencaching |
| `src/map/` | Kort: PMTiles-læser, PNG-afkoder, prikker, spor og geocaches |
| `lang/` | Sprogfiler (`en.txt`); dansk er kildesproget (`tools/gen_lang.py`) |
| `src/storage/` | SD-kort (indstillinger, log, kryptering, profil, egen skrivedriver), NVS-værktøj |
| `src/ui/` | Brugerfladen (LVGL), input, skærmdriver; `src/ui/lv/fonts/` er genererede fonte |
| `lib/dualmesh/src/` | Hardware-uafhængig kerne: scheduler, LoRa-tidsberegning, presets for begge net |
| `lib/meshcore/`, `lib/ed25519/` | Låst kopi af de MeshCore-filer, der bruges (opdateres med `tools/sync_meshcore.py`) |
| `host/` | Simulator og test, der kører på PC (CMake + Ninja) |
| `tools/` | Generatorer (fonte, emojis, tastaturlayouts, sprog), kortpakker (`tools/maps/`) og loghentning |
| `assets/logo/` | DualMesh-logoet (SVG, PNG, firmware-headere) |
| `fonts/` | Kildefonte med licenser |
| `docs/rapport/`, `docs/flash/` | Fejlrapport-siden og flash-siden (GitHub Pages) |
| `.github/workflows/` | Udgivelsesbyg (tag `v*`) og GitHub Pages |
| `keyboards/`, `lang/`, `maps/` | Kataloger (`index.txt`), som T-Deck'en henter fra |

Simulator og test på PC:

```bash
cmake -S host -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ && cmake --build build && ./build/sim && ./build/test_phy && ./build/test_i18n
```

## Licenser og tak

DualMesh er MIT. Den fulde liste med licenser står i [`THIRD_PARTY_NOTICES.da.md`](THIRD_PARTY_NOTICES.da.md). Den bygger på:

- [MeshCore](https://github.com/meshcore-dev/MeshCore) (MIT) – udvalgte filer i `lib/meshcore/`
- ed25519 af Orson Peters (zlib) – `lib/ed25519/`
- [LVGL](https://lvgl.io) 8.4 (MIT)
- rweather/Crypto (MIT) og densaugeo/base64 (MIT)
- Fonte under SIL Open Font License 1.1: Montserrat, JetBrains Mono, Noto Emoji og
  Noto Color Emoji (licenserne ligger i `fonts/*/OFL.txt`)

Kortdata: © OpenStreetMap-bidragydere (ODbL, openstreetmap.org/copyright) og Natural Earth
(public domain), via Protomaps' builds; fliserne tegnes af DualMesh selv og hentes aldrig fra
OpenStreetMaps egne flise-servere. Geocaches fra Opencaching via deres åbne API (OKAPI) med
brugerens egen nøgle.

Meshtastic-delen er skrevet ud fra den offentlige protokoldokumentation; der bruges ingen kode,
`.proto`-filer eller genereret kode fra Meshtastic-projektet (GPL-3.0).

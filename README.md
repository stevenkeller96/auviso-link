# auviso Link – Plug-in bauen und installieren

Das Plug-in macht die Verbindung zwischen Vectorworks und der auviso App **live**. Es öffnet in Vectorworks
eine kleine Palette „auviso Link“ (grüner Punkt = live). Solange sie offen ist, führt Vectorworks die Befehle der App
automatisch aus und schickt jede Änderung im Plan an die App. Man zeichnet ganz normal weiter.

Gebaut wird es aus dem offiziellen SDK-Beispielpaket von Vectorworks (es enthält das SDK samt Bibliotheken).

## Fertiges Plug-in installieren (ohne selbst zu bauen)

GitHub baut das Plug-in bei jeder Änderung automatisch:

| Rechner | Vectorworks | Download |
|---|---|---|
| Windows | 2027 | [auvisoLink-Windows-VW2027.zip](https://github.com/stevenkeller96/auviso-link/releases/download/neuester-build/auvisoLink-Windows-VW2027.zip) |
| Mac | 2026 | [auvisoLink-Mac-VW2026.zip](https://github.com/stevenkeller96/auviso-link/releases/download/neuester-build/auvisoLink-Mac-VW2026.zip) |
| Mac | 2027 | [auvisoLink-Mac-VW2027.zip](https://github.com/stevenkeller96/auviso-link/releases/download/neuester-build/auvisoLink-Mac-VW2027.zip) – Bibliothek aus den SDK-Quellen gebaut, VWMM aus SDK 2026 (offizielle Mac-Bibliotheken 2027 fehlen noch); läuft, getestet auf Apple Silicon am 28.12.2026 |

### Am einfachsten: direkt aus Vectorworks (Mac und Windows)

1. In Vectorworks **813 auviso Update** ausführen.
2. Frage „Das Plug-in 'auviso Link' ist noch nicht installiert … Jetzt installieren?“ mit **Ja** beantworten.
   Das Plug-in wird passend zu Rechner und Vectorworks-Version in den Plug-ins-Ordner gelegt.
   (Auf dem Mac so ohne Gatekeeper-Warnung, weil die Datei nicht über den Browser kommt.)
3. Vectorworks **neu starten** und weiter mit Schritt 4 „Installieren“ ab Punkt 3.

### Von Hand (Download im Browser)

* **Windows:** ZIP entpacken, `auvisoLink.vlb` **und** den Ordner `auvisoLink.vwr` in den Plug-ins-Ordner kopieren.
* **Mac:** ZIP entpacken, `auvisoLink.vwlibrary` in den Plug-ins-Ordner kopieren
  (`~/Library/Application Support/Vectorworks/2026/Plug-ins`). Weil die Datei aus dem Browser kommt, sperrt macOS sie –
  einmal im Terminal freigeben:

  ```
  xattr -dr com.apple.quarantine ~/Library/Application\ Support/Vectorworks/2026/Plug-ins/auvisoLink.vwlibrary
  ```

**Danach aktualisiert sich alles selbst:** Die auviso Tools prüfen alle 4 Stunden beim Start eines Befehls, ob hier eine
neue Version liegt, und installieren Skript und Plug-in automatisch (auch auf dem Mac). Von Hand: **813 auviso Update**.
Das Skript gilt sofort, das Plug-in nach dem nächsten Neustart von Vectorworks. Alte Versionen liegen in `~/auviso-link/backup`.

**Wichtig:** In der Skriptpalette die **einzeiligen Kurzbefehle** von der Kopierseite verwenden, nicht das ganze Skript
einfügen – nur so lädt jeder Befehl die aktuelle Datei, die das Update pflegt.

Inhalt: `python/auviso_Spotlight_Tools.py` (Skript), `version.json` (Version, Neuheiten, Plug-in-Prüfsumme),
`Examples2027/auvisoLink` und `Examples2026/auvisoLink` (Plug-in-Quellen, gleicher Code).

## Was du brauchst

| | Mac | Windows |
|---|---|---|
| Vectorworks 2027 | Xcode 26.3 | Visual Studio 2022 (17.12, Workload „Desktopentwicklung mit C++“) |
| Vectorworks 2026 | Xcode laut SDK 2026 | Visual Studio 2022 |

Dazu Git (oder GitHub Desktop) und ca. 2 GB freien Platz.

## 1. SDK-Beispielpaket holen

```
git clone https://github.com/VectorworksDeveloper/SDKExamples.git
```

## 2. auviso-Projekt hineinkopieren

Aus diesem Paket den Ordner `Examples2027/auvisoLink` nach `SDKExamples/Examples2027/` kopieren
(für Vectorworks 2026: `Examples2026/auvisoLink` nach `SDKExamples/Examples2026/`).
Die Projekte erwarten das SDK genau zwei Ordner höher (`../../VectorworksSDK/SDK2027`).

## 3a. Bauen auf dem Mac

1. `SDKExamples/Examples2027/auvisoLink/auvisoLink2027.xcodeproj` öffnen.
2. Schema **auvisoLink Release** wählen, *Product › Build*.
3. Ergebnis: `SDKExamples/Output/2027/_Output/Release/auvisoLink.vwlibrary`
4. Für andere Macs: unter *Signing & Capabilities* mit eurem Apple-Entwicklerkonto signieren (sonst blockiert Gatekeeper).
   Der GitHub-Build ist „ad hoc“ signiert – das reicht, wenn das Plug-in über 813 auviso Update installiert wird.
5. Für Vectorworks 2027 auf dem Mac braucht es `SDKLib/LibMac/Release` (libVWSDK.a, VWMM.framework) aus dem SDK-Download
   von Vectorworks; im öffentlichen GitHub-Paket fehlen diese für 2027 noch (für 2026 sind sie dabei).

## 3b. Bauen unter Windows

1. `auvisoLink2027.sln` in Visual Studio öffnen.
2. Oben **Release | x64** wählen, *Erstellen › Projektmappe erstellen*.
3. Ergebnis: `SDKExamples\Output\2027\_Output\Release\auvisoLink.vlb` (plus Ordner `auvisoLink.vwr`).

## 4. Installieren

1. Vectorworks beenden.
2. `auvisoLink.vwlibrary` (Mac) bzw. `auvisoLink.vlb` **und** `auvisoLink.vwr` (Windows) in den Plug-ins-Ordner
   des Benutzers kopieren – derselbe Ordner, in dem `auviso_Spotlight_Tools.py` liegt
   (oder 813 auviso Update erledigen lassen, siehe oben).
3. Vectorworks starten. Weil das Plug-in (noch) keine Credentials-Datei hat, meldet Vectorworks einen
   „unbekannten Entwickler“: unter *Extras › Plug-ins › Plug-in-Manager* das Plug-in **aktivieren**.
4. *Extras › Arbeitsumgebungen › Arbeitsumgebung bearbeiten › Menüs*: Befehl **auviso Link** (Kategorie „auviso“)
   in ein Menü ziehen, optional Tastenkürzel geben.
5. Menübefehl **auviso Link** ausführen → Palette erscheint, grüner Punkt „Live mit der auviso App“.
6. auviso App starten: oben steht jetzt **„Live mit Vectorworks“** (grün).

## Credentials (optional, ab Vectorworks 2026)

Damit die Warnung „unbekannter Entwickler“ wegfällt: eine `Credentials-auviso.json` (nicht im Repo, lokal aufbewahren) mit euren Daten ausfüllen und an
devsupport@vectorworks.net schicken. Vectorworks schickt eine Datei `Credentials….vst` zurück, die neben das
Plug-in in den Plug-ins-Ordner gehört. Pro Vectorworks-Version neu nötig.

## Wenn etwas nicht geht

* Palette zeigt roten Punkt „Python-Fehler“: Fehlermeldung steht in `~/auviso-link/plugin_error.txt`.
  Meist liegt `auviso_Spotlight_Tools.py` nicht im Plug-ins-Ordner oder ist älter als v4.9.0.
* App zeigt „Sync-Modus“ statt „Live“: Palette „auviso Link“ ist zu oder pausiert.
* Ohne Plug-in funktioniert weiterhin der Skriptbefehl **812 auviso Link Sync**.

## Technik (für Entwickler)

* `Source/WebPalette/ExtExampleWebPalette.cpp` – Web-Palette (Takt 300 ms über `vwAPI.tick`, läuft im Hauptthread),
  Menübefehl, `IObjUpdateSupport` (kNotifyEditChange/SelChange/DocChange … → Stand neu senden)
* `Source/WebPalette/AuvisoLinkCore.h` – wann Python laufen muss (Befehle in der Inbox sofort, Zeichnungsänderungen
  entprellt 600 ms), Heartbeat alle 2 s
* Python über `IPythonScriptEngine::ScriptContext_Begin/Run`, persistente Engine (`varPersistentPythonEngine`)
* `auvisoLink.vwr/html/index.html` – Oberfläche der Palette (reines HTML/JS, kein Build-Schritt)
* Aufbau nach dem offiziellen SDK-Beispiel *WebPaletteExample*. Protokoll: `LINK_PROTOCOL.md`.

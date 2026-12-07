# auviso Link – Protokoll `auviso-link/1`

Austausch zwischen **Vectorworks** (Python-Engine im Skript `auviso_Spotlight_Tools.py`, angestossen vom
C++-Plug-in *auviso Link* oder vom Befehl *auviso Link Sync*) und der **auviso Desktop-App** (Mac/Windows).

Transport: ein lokaler Ordner, kein Netzwerk-Port, keine Firewall-Freigabe.

| Datei | Richtung | Inhalt |
|---|---|---|
| `~/auviso-link/state.json` | VW → App | kompletter Stand (siehe unten), `seq` zählt hoch, nur bei Änderung neu geschrieben |
| `~/auviso-link/heartbeat.json` | VW → App | `{"time", "doc", "mode": "plugin" \| "python", "tools_version"}` – Plug-in alle 2 s |
| `~/auviso-link/inbox/<sortierbar>-<id>.json` | App → VW | ein Befehl pro Datei; VW führt sie in Namensreihenfolge aus und löscht sie |
| `~/auviso-link/outbox/<id>.json` | VW → App | Ergebnis `{"id","type","ok","message","changed":[uid],"time"}` |

Alle Dateien werden atomar geschrieben (`.tmp` + Umbenennen). Pfad `~` = Benutzerordner (Mac `/Users/<name>`,
Windows `C:\Users\<name>`).

## Befehle (App → VW)

```json
{"id":"a1b2","type":"ping"}
{"id":"a1b3","type":"snapshot"}
{"id":"a1b4","type":"set_fields","items":[{"uid":"…","fields":{"fid":"101","universe":"1","address":"17"}}]}
{"id":"a1b5","type":"set_record","uid":"…","record":"auviso Cable Path","fields":{"Kabeltyp":"CEE16","Stücke":"20+10"}}
{"id":"a1b6","type":"select","uids":["…","…"],"zoom":true}
{"id":"a1b7","type":"run_tool","tool":"dmx_auto_patcher","uids":["…"]}
```

* `set_fields` – Scheinwerfer: `fid unit position universe address soca_box soca_plug mode`
* `set_record` – Datensätze `auviso Box`, `auviso Stromverteiler`, `auviso Ausgangspunkt`, `auviso Cable Path`
* `run_tool` – jedes Tool aus `state.data.tools[].func`; optional vorher markieren (`uids`). Tools mit Dialog
  zeigen ihren Dialog in Vectorworks.

## Stand (`state.json`)

```json
{"protocol":"auviso-link/1","source":"vectorworks","tools_version":"4.9.0","doc":"Projekt","seq":12,
 "time":"2026-12-07T11:49:38","reason":"tick|commands|tool|snapshot","hash":"…",
 "data":{"fixtures":[{"uid","fid","unit","type","mode","position","universe","address","footprint",
                      "soca_box","soca_plug","weight","watts","layer","class","x","y","z"}],
         "boxes":[{"uid","ID","Typ","Gewerk","Eingang","Ausgänge"}],
         "distributors":[{"uid","ID","Feed","Gewerk","Soca Prefix","Soca Start","Soca Count"}],
         "outputs":[{"uid","ID","Name","Gewerk"}],
         "paths":[{"uid","ID","Art","Von","Nach","Kabeltyp","Länge m","Stücke","Anzahl","Gewerk","Reserve m"}],
         "hoists":[{"uid","id","type","capacity","height","position"}],
         "trusses":[{"uid","type","length","kg","position"}],
         "tools":[{"tab","section","label","func","hint","help"}],"tabs":[…],"cable_types":[…]}}
```

`uid` = Vectorworks-Objekt-UUID (`GetObjectUuid`), sonst eine eigene ID im Datensatz `auviso Link`.

## Live-Betrieb

Das C++-Plug-in ruft im Leerlauf von Vectorworks (Hauptthread) etwa alle 300 ms
`auviso_Spotlight_Tools.link_tick("plugin")` auf. Die Funktion führt neue Befehle aus, schreibt `state.json` nur
bei Änderungen und aktualisiert `heartbeat.json`. Ohne Plug-in übernimmt der Befehl **812 auviso Link Sync** denselben
Durchgang auf Tastendruck; zusätzlich meldet jedes Tool nach dem Ausführen automatisch den neuen Stand.

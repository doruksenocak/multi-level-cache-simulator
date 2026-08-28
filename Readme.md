# Memory Cache Projekt

## 1. Projektübersicht

Dieses Projekt implementiert ein mehrstufiges, inklusives Cache-System in SystemC:
- Es unterstützt Lese- und Schreibzugriffe sowie **1 - 3 Cache-Level**, unterschiedliche Zeilengrößen und Latenzen

- Cache-Level näher an der CPU sind schneller und kleiner

- Unterstützt direct mapping und fully associative mapping (mit LRU - Ersetzungsstrategie)

- Es parst die CLI Argumente der Spezifikationen des Cache-Moduls mithilfe von *getopt_long* und leitet diese Eingaben an das SystemC Programm weiter. Ebenso werden Anfragen an den Cache aus einer csv-Datei eingelesen und weitergeleitet.
- Rahmenprogramm in C parst auch die zusätzlichen optionalen Eingaben für Spezifikationen des maximalen Taktzyklus, des Tracefile und der help Nachricht für alle Informationen und Parametern

- Am Ende werden die Ergebnisse auf der Konsole ausgegeben; bei einer invaliden Eingabe oder einer invaliden csv-Datei terminiert das Programm und gibt eine Fehlermeldung aus.

- Das Memory-Cache-Modul ist aufgeteilt in das Hauptmodul und drei Untermodule für die Cache-Levels; diese Fragen bei bei einem Miss Daten aus dem Hauptmodul an
  → Miss in allen Levels führt zu Anfrage bei Hauptspeicher
  → beim einem Schreibzugriff wird der neue Wert automatisch gecached

- In den Cache-Levels werden die Daten in einem Vektor von Cachezeilen gespeichert, die jeweils Informationen über den Tag sowie die LRU-Nummer enthalten. Die Daten werden Byteweise in einem Vektor gespeichert. 2

- ein Simulation-Controller führt zusammen mit einem C-Programm die Simulation aus und gibt die Ergebnisse zurück an das C-Program
### 1.1 Aufgabenverteilung

| Doruk Senocak                              | Franz Wittmann                                 | Deniz Ozan Kiciman  |
| ------------------------------------------ | ---------------------------------------------- | ------------------- |
| Parsing der CLI Argumente                  | Implementierung der SystemC-Komponenten        | Dokumentation des Projektberichts      |
| Implementierung von C und C-Header Dateien | Implementierung der C++ Dateien der Simulation | Präsentationsfolien |
| Implementierung von MakeFile               | Implementierung der build-Datei                | Literaturrecherche  |
Bei Fehlerbehebung und Finalisierung half jedes Gruppenmitglied in allen Teilbereichen.

## 2. Literaturrecherche:

#### 2.1 Definitionen [*Quelle*](quellen.md#3):

**Cache-Ebenen**:
- Moderne Prozessoren nutzen mehrere Cache-Stufen, um Daten möglichst schnell bereitzustellen:

| L1                                           | L2                                    | L3                                                                    |
| -------------------------------------------- | ------------------------------------- | --------------------------------------------------------------------- |
| - schnell<br>- klein<br>- direkt am CPU-Kern | - größer als L1<br>- langsamer als L1 | - deutlich langsamer<br>- größte Kapazität<br>- für mehrere CPU-Kerne |

**Mapping-Strategie**:

- bestimmt, wo im Cache ein bestimmter Speicherblock abgelegt wird
- beeinflusst, wie oft ein Zugriff ein Treffer (Hit) oder ein Fehler (Miss) wird.
- **Übliche Strategien**:
    - Direct-Mapped
    - Fully Associative
    * Set-Associative

**Direct-Mapped Cache**:
- jeder Speicherblock immer an genau einer Zeile im Cache
- einfach implementierbar
- Blöcke werden oft verdrängt, auch wenn der Cache nicht voll ist


**Fully Associative Cache**:
- Speicherblock kann an jeder Zeile im Cache stehen
- aufwendigere Implementierung
- Blöcke werden nur verdrängt, wenn der Cache voll ist

**Cache-Zeile (Cache Line)**:
- in modernen CPUs meist 64 Byte
- Cachezeile größer als ein Byte, um räumliche Lokalität auszunutzen

### 2.2 Typische Größen und Latenzen moderner Caches [*Quelle*](quellen.md#1)

| Ebene | Typische Größe   | Latenz (ns) | Zeilengröße |
| ----- | ---------------- | ----------- | ----------- |
| L1    | 32 KB pro Kern   | ~1ns        | 64 Byte     |
| L2    | 256 KB pro  Kern | ~4ns        | 64 Byte     |
| L3    | ≥ 8 MB (gesamt)  | ~40ns       | 64 Byte     |


### 2.3 Replacement-Strategien [*Quelle*](quellen.md#2)

1. FIFO (First In, First Out)
    - entfernt immer das älteste Objekt, wenn der Speicher voll ist
    - Vorteile:
        - einfache Implementierung
        - einfache Berechnung
    - Nachteile:
        - Ignoriert Zugriffshäufigkeit
        * Meist sehr schlechte Performance

2. LRU (Least Recently Used)
    - entfernt immer das Objekt, das am längsten nicht genutzt wurde
    - Vorteile:
        - Gut bei kurzzeitiger Wiederverwendung (zeitliche Lokalität)
        * Einfach und effizient
    * Nachteile:
        * Anfällig für sogenannte "Scan-Sequenzen"
        * Keine Berücksichtigung der Zugriffshäufigkeit

3. LFU (Least Frequently Used)
    - entfernt das am seltensten genutzte Objekt
    - Vorteile:
        * Gut bei langfristig populären Inhalten (z.B. Hotspots)
        - Scan-resistent (vermeidet Cache-Verschmutzung durch einmalige Zugriffe)
    - Nachteile:
        - Beliebte alte Inhalte bleiben lange, auch wenn sie veraltet sind (Cache Pollution)
        * Neue Inhalte haben geringe Chancen, im Cache zu bleiben
        * Bei „In-Cache“-Variante: Informationsverlust bei Auslagerung

4. ARC (Adaptive Replacement Cache)
    - dynamischer Wechsel zwischen LRU- und LFU-Verhalten durch Ghost-Listen und selbsttuning Mechanismus
    - Vorteile:
        - Kombiniert Vorteile von LRU und LFU
        * Scan-resistent
        * Gute Performance in verschiedensten Zugriffsmustern
        * Kein manuelles Tuning nötig
	 - Nachteile:
        * Patentiert (von IBM), daher eingeschränkte Nutzung
        * Komplexer als LRU

*Unser Projekt nutzt LRU, da es einen guten Kompromiss zwischen Komplexität und Trefferrate bietet.*

### 2.4 Speicherzugriffsverhalten eines speicherintensiven Algorithmus

Wir haben uns für die Matrixmultiplikation als Algorithmus entschieden, da sie leicht zu implementieren, aber speicherintensiv ist. Der Algorithmus umfasst drei verschachtelte Schleifen und greift wiederholt auf Elemente aus drei Matrizen zu: A, B und C. Er berechnet „C\[i]\[j] += A\[i]\[k] * B\[k]\[j]“.

Das bedeutet, dass wir für jedes Ausgabeelement C\[i]\[j]:
- Lesen von A\[i]\[k]
- Lesen von B\[k]\[j]
- Lesen des aktuellen Werts von C\[i]\[j]
- Schreiben des aktualisierten Ergebnisses in C\[i]\[j]

→ jede Berechnung führt vier Speicherzugriffe aus (3R + 1W)

→ 4 x N³ Speicherzugriffe in Tracefile
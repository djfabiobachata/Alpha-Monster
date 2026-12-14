## Alpha Monster 1.1.2

**English** · [Italiano](#italiano)

### New in 1.1.2 - no more lock-ups

- **Fixed: the plug-in could stop working after a while.** After some minutes of use it could go silent (or stop processing) until it was removed from the track and inserted again. The cause was an invalid value (NaN / Inf, for example from the host or another plug-in) getting stuck inside the processing. Invalid input is now cleaned, and if anything goes wrong inside, the plug-in resets itself within one audio block and keeps working.

### New in 1.1.1 - much lighter on the CPU

- The Alpha Monster Master window used almost a full CPU core to redraw itself (about 30 ms per frame), which could make the whole system stutter. Static artwork is now rendered once and reused, meters repaint only when they change and the live spectrum runs at 15 fps: the interface now needs about 3% of a core (about 30 times less).
- Audio processing is slightly lighter too (about 1.4% of a core per instance at 48 kHz / 128 samples).
- The Alpha Monster Mix and its Player benefit from the same optimisations.

### New in 1.1.0 - Alpha Monster Master

- **Reference waveform** under the VU meter: click anywhere to listen to the reference from that point.
- **BOOST** knob: adds level (up to +6 dB) and soft saturation, to taste.
- **BYPASS** (also exposed to the DAW as the plug-in bypass), latency-compensated and click-free.
- New graphite / orange / cyan look, different from Alpha Monster Mix.

### Downloads

| System | File |
|---|---|
| macOS 10.15+ (Apple Silicon + Intel) | `AlphaMonster-1.1.2-macOS.pkg` (installer) or `.zip` |
| Windows 10/11 64-bit | `AlphaMonster-1.1.2-Windows-Setup.exe` (installer) or `.zip` |

Instructions: [docs/INSTALL.md](https://github.com/djfabiobachata/Alpha-Monster/blob/main/docs/INSTALL.md). The packages are not signed with Apple/Microsoft certificates: on first launch use **right-click → Open** on macOS and **Run anyway** on Windows.

### What's inside (since 1.0.0)

- **Alpha Monster Mix** (app, English interface): AI separation into 6 instruments (Demucs v4, model included). For each instrument it analyses level, pan, mono/stereo and width, depth, reverb, tone and dynamics. It mixes your song, from separate tracks or from a stereo mix, following the reference, and exports the mix, the processed tracks and a parameter report.
- **Player**: waveforms of the reference, your original song and the result (mixes and single tracks/stems), play/pause, click-to-seek playhead, mute/solo per lane, A/B between sections and level match.
- **Alpha Monster Master** (VST3 / AU / standalone): analysis of the reference mastering and mastering of your song with 31-band match EQ, automatic glue compressor, 3-band width, true-peak limiter, loudness match and A/B listening.

---

<a id="italiano"></a>

### Italiano

**Novità 1.1.2 - niente più blocchi:** dopo qualche minuto di utilizzo il plug-in poteva ammutolirsi (o smettere di lavorare) finché non veniva tolto dalla traccia e rimesso. La causa era un valore non valido (NaN / Inf, per esempio dalla DAW o da un altro plug-in) che restava intrappolato nell'elaborazione. Ora l'ingresso non valido viene ripulito e, se qualcosa va storto all'interno, il plug-in si azzera da solo entro un blocco audio e continua a funzionare.

**Novità 1.1.1 - molto più leggero:** la finestra di Alpha Monster Master usava quasi un core intero per ridisegnarsi (circa 30 ms a fotogramma) e poteva far scattare tutto il sistema. Ora la grafica fissa viene disegnata una volta sola, gli indicatori si ridisegnano solo quando cambiano e lo spettro dal vivo va a 15 fps: l'interfaccia richiede circa il 3% di un core (circa 30 volte meno). Anche l'audio è un po' più leggero (circa 1,4% di un core per istanza a 48 kHz / 128 campioni).

**Novità 1.1.0 - Alpha Monster Master:** forma d'onda del reference sotto il VU meter (clic per ascoltare da un punto preciso), manopola **BOOST** (volume fino a +6 dB e saturazione morbida), **BYPASS** compensato in latenza, nuova grafica grigio / arancio / ciano.


| Sistema | File |
|---|---|
| macOS 10.15+ (Apple Silicon + Intel) | `AlphaMonster-1.1.2-macOS.pkg` (installer) oppure `.zip` |
| Windows 10/11 64 bit | `AlphaMonster-1.1.2-Windows-Setup.exe` (installer) oppure `.zip` |

Le istruzioni sono in [docs/INSTALLAZIONE.md](https://github.com/djfabiobachata/Alpha-Monster/blob/main/docs/INSTALLAZIONE.md). I pacchetti non sono firmati con certificati Apple/Microsoft: al primo avvio serve **clic destro → Apri** su macOS ed **Esegui comunque** su Windows.

- **Alpha Monster Mix** (app, interfaccia in inglese): separazione IA in 6 strumenti (Demucs v4, modello incluso). Per ogni strumento analizza volume, pan, mono/stereo e larghezza, profondità, riverbero, tono e dinamica. Mixa il tuo brano, da tracce separate o da un mix stereo, seguendo il reference ed esporta il mix, le tracce processate e il report dei parametri.
- **Player**: forme d'onda di reference, brano originale e risultato (mix e singole tracce/stem), play/pausa, testina spostabile con un clic, mute/solo per traccia, A/B tra le sezioni e level match.
- **Alpha Monster Master** (VST3 / AU / standalone): analisi del mastering del reference e mastering del tuo brano con match EQ a 31 bande, glue compressor automatico, width a 3 bande, limiter true-peak, loudness match e ascolto A/B.

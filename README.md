# Flashlight

Aggiunge a Lara una torcia elettrica, fissata allo spallaccio dello zaino. Si accende e si spegne con F, con il suo clic, e illumina davvero il
livello: un fascio stretto e lungo al centro, una luce debole ai lati, ombre dietro i muri. Funziona con la grafica nuova e con quella
classica. È una mod per TR Mod Loader e **Tomb Raider I-III Remastered**.

Versione 0.2.

## Giochi

| Gioco | Cartella | Stato |
|---|---|---|
| Tomb Raider I | `1` | da provare nel gioco |
| Tomb Raider II | `2` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider III | `3` | la 0.1 parte nel gioco, la 0.2 è da provare |

## Installare

Scarica lo zip dell'ultima versione dalle [Release](../../releases/latest) ed estrailo in una cartella qualsiasi, non in quella del gioco.

Serve prima **TR Mod Loader 0.10.0 o successivo** (repository `tr-mod-loader`). Poi, a gioco chiuso:

1. copia il contenuto di `dist\1` nella cartella `1` del gioco per Tomb Raider I, quello di `dist\2` nella `2` per il II
   e quello di `dist\3` nella `3` per il III: `flashlight.dll` finisce in `mods`;
2. avvia il gioco, premi F11, apri "Loader e mod" e accendi `flashlight.dll`;
3. riavvia il gioco.

## Usare

Con F, mentre giochi, la torcia si accende e si spegne. All'avvio del gioco è sempre spenta. Con F11, alla pagina "Torcia":

| Voce | |
|---|---|
| Luce | accende e spegne la torcia, come il tasto |
| Tasto | all'inizio F |
| Spalla | sinistra o destra |
| Luminosità | dal 25 al 200% |
| Portata (blocchi) | fin dove arriva il fascio, da 4 a 20; un blocco è lungo come i grandi cubi su cui Lara si arrampica |
| Luce ai lati | quanto è forte la luce intorno al fascio; 0% = solo il fascio |
| Colore | caldo, neutro, freddo, rosso, verde, blu o viola |
| Segue la visuale in alto e in basso | la torcia si inclina con la telecamera; spento, si muove solo con Lara |
| I muri fermano la luce | spento, la luce attraversa i muri: da provare se ci sono zone buie dove non dovrebbero esserci |
| Clic dell'interruttore | il volume del clic; 0% = nessun suono |
| Stato | se la luce è entrata nella grafica del gioco; se no, il motivo è in `loader.log` |

La prima volta che si entra in un livello il gioco può fermarsi per uno o due secondi: la scheda grafica prepara gli shader con la luce.
Poi se li ricorda, finché non cambiano il driver, il gioco o la mod.

### Limiti

- I muri sono quelli della griglia del livello (blocchi, pavimenti, soffitti, porte chiuse): statue, colonne sottili, nemici e Lara
  stessa ricevono la luce ma non fanno ombra.
- Un cancello chiuso ferma la luce anche se è fatto di sbarre. Dove due stanze si sovrappongono un po' di luce può passare da una all'altra.
- La luce non si riflette sull'acqua, e non illumina gli oggetti disegnati come immagini piatte (fiamme, spruzzi).
- I nemici non si accorgono della torcia.

## Come funziona

La mod non modifica nessun file. In memoria aggiunge la luce ai 32 tipi di shader con cui il gioco disegna stanze, oggetti e personaggi
(`src\shaders.cpp`), e li fa ricompilare al loro posto (`src\gl.cpp`); a torcia spenta l'immagine è identica a quella del gioco. A ogni
fotogramma dice loro dov'è la torcia e dove punta (`src\beam.cpp`), e quali settori intorno a Lara sono pieni (`src\walls.cpp`).

## Lingue

Nel codice i testi sono in inglese; le traduzioni sono in `lang\`, un file per lingua con righe `inglese = traduzione`, per
tutte le lingue del gioco. Il loader li mostra nella lingua del gioco. `build.ps1` controlla che i testi corrispondano al codice.

## Compilare

Serve solo PowerShell 7.

    .\build.ps1          # crea flashlight.dll in dist\1\mods, dist\2\mods e dist\3\mods
    .\build.ps1 -Test    # la crea ed esegue le prove

Il compilatore è quello di `tr-mod-loader`, se quella repository è nella cartella accanto e l'ha già scaricato; altrimenti
viene scaricato in `.toolchain\` (circa 180 MB, 700 su disco). Non installa nulla: per toglierlo basta cancellare la cartella.

Le prove controllano la torcia in una partita simulata, i muri in tutti i livelli dei tre giochi (quello che da un punto
si vede davvero, contro quello che la luce raggiunge), la luce negli shader del gioco con la
scheda grafica di questo computer, e caricano la mod nel loader compilato. Servono il gioco (la sua cartella viene solo letta) e
`tr-mod-loader` compilato; se manca qualcosa viene saltato. La prova della luce lascia in `build\run-...\gl` delle immagini da guardare:
l'inizio delle Caverne, con pietre finte sulle pareti vere, a torcia spenta (`dark.bmp`), accesa (`light.bmp`) e nei vari colori.

`sdk\` è una copia di quella del loader. Per aggiornarla, con le due repository affiancate: `.\tools\update-sdk.ps1`. Una mod
compilata con un SDK più nuovo del loader installato non parte, e il menu lo dice.

## Pubblicare una versione

1. Cambia la versione in `src\flashlight.cpp` (`TRML_MOD`), in `src\flashlight.rc` (due volte) e in questo README ("Versione ..."): se non coincidono, `build.ps1` si ferma e lo dice.
2. Prova con `.\build.ps1 -Test` e nel gioco: su GitHub il gioco non c'è, e le prove che ne hanno bisogno vengono saltate.
3. Fai il commit e il push su `main`.

GitHub compila, esegue le altre prove e pubblica la versione tra le [Release](../../releases), con il tag `v<versione>`, lo zip di
`dist` e l'elenco dei commit dalla versione precedente. Un push che non cambia la versione non pubblica nulla. Il lavoro è in
[release.yml](.github/workflows/release.yml); lo stesso zip si fa qui con `.\tools\package.ps1`, che lo mette in `build\`.

## Cartelle

| | |
|---|---|
| `src` | la mod |
| `lang` | le traduzioni |
| `sdk` | l'interfaccia con il loader |
| `tests` | le prove |
| `tools` | il compilatore, il controllo delle traduzioni, la versione e lo zip, `update-sdk.ps1` |

## Crediti

Gli indirizzi di Tomb Raider I vengono in parte da Tomb Raider Remastered Remastered (linerec, MIT).

## Licenza

Da scegliere. I file di `sdk` vengono da TR Mod Loader e sono MIT: vedi `sdk\LICENSE`.

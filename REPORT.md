# Report di revisione e ottimizzazione

## Risultato

Il progetto ora compila nativamente su macOS e include un test automatico di caricamento configurazioni e ciclo di vita di un’emergenza. Ho mantenuto la coda POSIX su Linux; su macOS il client e il server comunicano tramite socket Unix locali, perché macOS non offre `mqueue`.

## Regole concordate

- `delay` è l’attesa prima dell’invio della richiesta.
- Priorità 0 non ha timeout; priorità 1 scade in 30 secondi e priorità 2 in 10, contando attesa e tempo di arrivo stimato.
- Le coordinate sono indici della griglia: x in `[0, width-1]`, y in `[0, height-1]`.
- Se mancano soccorritori, l’emergenza resta in attesa; tra quelle gestibili viene scelta prima la priorità numericamente maggiore, poi quella arrivata prima.
- Coda piena o limite di 100 emergenze: rifiuto registrato nel log.
- `exit` ferma l’accettazione e completa le emergenze accettate.

## Problemi corretti e modifiche

1. **Firma e logging di `parse_env`:** prima i chiamanti usavano una firma incompatibile e il client poteva usare il logger non inizializzato. Ora `env.h` dichiara la firma condivisa; il client non attiva il logging di configurazione.
2. **Parsing insicuro/incompleto:** i vecchi parser leggevano file a blocchi e usavano buffer/macro senza limiti; potevano leggere oltre la fine o corrompere memoria. I parser di configurazione e le richieste ora elaborano righe intere, validano i numeri e rifiutano input malformati. Il client controlla argomenti, file, aperture e invii.
3. **Scheduling e concorrenza:** rimosso il vecchio percorso con slot condivisi, coda che poteva scartare richieste e indice errato al riavvio di un thread. Il nuovo scheduler protegge le risorse con mutex, accoda le richieste, applica priorità e timeout, ritenta quando le risorse sono occupate e attende il completamento durante `exit`.
4. **Gestione delle risorse:** la configurazione fallisce in modo esplicito se un tipo richiede più soccorritori di quelli disponibili; le allocazioni e i file vengono controllati e le strutture allocate vengono liberate.
5. **Supporto macOS:** aggiunto `queue.c` con trasporto specifico per piattaforma e compatibilità dei thread C11 su macOS. Su Linux rimane la message queue POSIX originale.
6. **Build e documentazione:** il Makefile ora collega correttamente i componenti, offre `make test`, e il README spiega avvio server/client su Mac e formato dei comandi.

## Test e verifiche svolti

- `make clean && make`: compilazione completata su macOS Apple Silicon con Clang.
- `make test`: superato; controlla il parsing di `env.conf`, `rescuers.conf`, `emergency_types.conf` e il completamento di un’emergenza simulata.
- Prova manuale del client: inviata un’emergenza e inviato il comando `exit`; il server ha registrato avvio, accettazione e arresto.
- `git diff --check`: nessun errore di whitespace.

## Limiti residui

- Il test automatico usa la configurazione presente e una richiesta con viaggio nullo: non copre ancora sistematicamente timeout, priorità concorrenti, messaggi malformati, pieno carico o arresto con più emergenze pendenti.
- Il trasporto macOS è un socket datagram locale, non una coda persistente: se il server non è avviato, l’invio fallisce (invece di lasciare una richiesta in coda).
- La verifica Linux non è stata eseguita in questo Mac; il ramo POSIX è mantenuto, ma andrebbe ricompilato nell’ambiente Linux previsto per la consegna.
- La gestione di `SIGINT`/chiusura del terminale non è stata aggiunta: usare `./client exit` per un arresto ordinato.

## Come eseguire su Mac

Dalla cartella del progetto:

```sh
make clean
make
make test
```

Terminale 1:

```sh
./server
```

Terminale 2, stessa cartella:

```sh
./client Furto 10 10 0
./client Incidente 100 100 2
./client -f emergenze.txt
./client exit
```

Il file per `-f` contiene una richiesta per riga nel formato `nome x y attesa_secondi`. I file `.conf` devono restare nella cartella di lavoro. I log sono in `progetto_estivo.log`.

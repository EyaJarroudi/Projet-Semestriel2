# Guide d'Intégration Hardware-Software (ESP32 SIM800L vers Backend Node.js)

Ce guide résume toutes les étapes nécessaires pour relier physiquement ta carte LilyGo T-Call V1.3 (ESP32 + SIM800L) à ton serveur backend Node.js.

## 1. Démarrer le Serveur Backend

C'est le "cerveau" qui va recevoir les données du capteur.

1.  Ouvre un terminal dans le dossier `backend`.
2.  Lance la commande :
    ```bash
    npm run dev
    ```
3.  Le serveur doit afficher qu'il écoute sur le port **4000**.
    > [!IMPORTANT]
    > Ce terminal doit rester ouvert en permanence pendant que ton ESP32 fonctionne.

## 2. Créer le Tunnel (Le Pont)

Ton ESP32 utilise le réseau mobile (GSM/3G) et ne connaît pas ton adresse IP locale (`localhost` ou `192.168.x.x`). Il faut créer une URL publique temporaire qui pointe vers ton port 4000.

1.  Dans un **NOUVEAU** terminal (au choix), lance un tunnel. Nous avons vu que `localtunnel` était parfois instable. Voici deux options :

    **Recommandation (Cloudflare quick tunnel)** — plus stable que `localtunnel`.

    ```bash
    npx cloudflared tunnel --url http://localhost:4000
    ```

    _Cherche l'URL qui se termine par `.trycloudflare.com` (ex: `xxxxx.trycloudflare.com`)._

    **Si tu préfères un outil alternatif (instable parfois)**

    ```bash
    npx localtunnel --port 4000
    # ou
    npx pinggy --port 4000
    ```

    _Ces outils créent aussi une URL publique mais peuvent fermer la session plus souvent._

2.  **Copie cette URL** (sans le `http://` ou `https://`).

    > [!WARNING]
    > Si tu fermes ce terminal ou que ton PC s'endort, l'URL changera. Il faudra refaire cette étape et mettre à jour le code Arduino.

    > Remarque pour l'ESP32
    >
    > - Dans le sketch `esp32/esp32_sim800l_ingest/esp32_sim800l_ingest.ino` remplace la variable `server[]` par l'hôte obtenu (ex: `xxxxx.trycloudflare.com`) — **sans** `http://` ni `https://`.
    > - Laisser `port = 80` si tu utilises l'URL fournie par les quick-tunnels (cloudflared forwarde HTTP). Si tu exposes seulement HTTPS, il faudrait utiliser TLS côté appareil (plus complexe) ou garder cloudflared en HTTP.

## 3. Provisionner le Capteur (Base de données)

Pour des raisons de sécurité, ton backend (via Fastify `ingest.routes.ts`) refuse les données d'un capteur s'il n'existe pas déjà dans la base de données.

1.  Ouvre un **3ème** terminal dans le dossier `backend`.
2.  Lance Prisma Studio :
    ```bash
    npx prisma studio
    ```
3.  Dans l'interface web (généralement `http://localhost:5555`), ouvre la table **`Sensor`**.
4.  Clique sur **Configure/Add record** et remplis _exactement_ ces valeurs :
    - `trapId` : **`PIEGE_RODENT_01`**
    - `deviceId` : **`ESP32_WROVER_EYA`**
    - `status` : **`ARMED`** (Choisis dans la liste déroulante)
5.  Clique sur l'énorme bouton vert **"Save 1 change"** en haut.

## 4. Configurer et Flasher le Code Arduino

C'est ici qu'on met l'URL du tunnel dans le matériel.

1.  Ouvre le fichier `esp32_sim800l_ingest.ino` dans l'Arduino IDE.
2.  Modifie la variable `server[]` avec la **NOUVELLE URL** obtenue à l'Étape 2 (sans `https://` ni `http://`).

    ```cpp
    // ❌ MAUVAIS : "https://ton-lien.trycloudflare.com"
    // ✅ BON : "ton-lien.trycloudflare.com"
    const char server[]   = "ton-lien.trycloudflare.com";
    const int  port       = 80; // Toujours 80 pour les tunnels publics
    ```

3.  Vérifie que la variable `apiKey` contient bien ta clé de l'environnement (ex: `"dev-admin-bootstrap-key"`).
4.  **Téléverse (Upload)** le code vers ton ESP32.

## 5. Vérification Finale (Le Moniteur Série)

1.  Dans Arduino IDE, ouvre le **Moniteur Série** (Outils -> Moniteur Série).
2.  Règle la vitesse sur **115200 baud**.
3.  Tu devrais voir la séquence de démarrage :
    - Initialisation...
    - Connexion réseau...
    - GPRS OK.
    - Envoi HTTP au backend...
4.  Le moment de vérité : tu dois voir **`Statut HTTP: 200`**.
    - Si tu vois `503` : Ton tunnel (Cloudflare/Pinggy/Localtunnel) s'est fermé, ou ton serveur `npm run dev` a planté.
    - Si tu vois `408` : Le réseau bloque. Assure-toi que les lignes `bypass-tunnel-reminder` et `User-Agent` sont bien dans ton code d'envoi.
5.  Dès que le statut est `200`, retourne sur **Prisma Studio**.
6.  Regarde la table **`TelemetryUplink`** ou la colonne `lastActivityAt` dans `Sensor` pour constater l'arrivée des données en temps réel !

---

## Mises à jour récentes et dépannage (avril 2026)

Ces notes résument des améliorations et diagnostics récents effectués durant l'intégration.

- Tunnel recommandé : **Cloudflare quick-tunnel** (`npx cloudflared tunnel --url http://localhost:4000`).
  - Lance la commande dans un terminal séparé et copie l'URL publique affichée (ex: `guards-attempting-connect-timber.trycloudflare.com`).
  - Si le quick-tunnel change d'URL (session temporaire), mets à jour `server[]` dans le sketch.
  - Pour la production, crée un tunnel nommé (persistant) via un compte Cloudflare.

- Sketch : comportements et flags utiles
  - Fichier : `esp32/esp32_sim800l_ingest/esp32_sim800l_ingest.ino`.
  - Variables importantes :
    - `server[]` : mettre l'hôte quick-tunnel (sans `https://`).
    - `apiKey[]` : vérifier la clé (ex: `dev-admin-bootstrap-key`).
    - `SIMULATE_SENSOR` : `1` pour valeurs simulées (utile pour tester sans capteur branché), `0` pour lire le capteur réel.
    - `SIMULATE_TRIGGER` : `1` force l'état déclenché (utile pour tester l'envoi SMS), `0` pour comportement normal.
  - Le sketch inclut maintenant :
    - Diagnostics TCP (tests vers les IP du tunnel et des IP publiques comme `1.1.1.1`).
    - Test de résolution DNS via le modem (`connect(host)`), et fallback automatique vers les IP du tunnel si DNS modem échoue.
    - Tentatives HTTP avec retry (3 tentatives par défaut) et affichage du `Statut HTTP` + réponse JSON.
    - Journalisation du résultat d'envoi SMS `sendSMS returned: OK|FAIL`.

- Ce que tu verras dans le Moniteur Série (extrait) :
  - "GPRS OK !" — le modem est prêt.
  - "Tests TCP diagnostics:" puis plusieurs lignes "-> TCP OK" ou "-> echec TCP".
  - "Test connect(host) for DNS (modem) ..." puis soit "-> connect(host) OK" (DNS modem ok) soit "-> connect(host) echec" (utilise fallback IP).
  - "HTTP attempt 1..." puis "Statut HTTP: 200" et la réponse JSON — succès complet.
  - Si le capteur est déclenché, tu verras "ALERTE ! Envoi SMS..." puis "sendSMS returned: OK" ou "FAIL".

- Commandes de test (depuis ton PC)
  - Tester via l'IP du Cloudflare edge (utile quand DNS local retourne l'IP mais le tunnel nécessite Host header) :
    ```bash
    curl -v \
      -H "Host: <your-trycloudflare-host>" \
      -H "x-api-key: dev-admin-bootstrap-key" \
      -H "Content-Type: application/json" \
      -d '{"trapId":"PIEGE_RODENT_01","deviceId":"ESP32_WROVER_EYA"}' \
      http://104.16.230.132/api/ingest/gsm
    ```
  - Tester directement vers l'URL publique fournie par cloudflared :
    ```bash
    curl -v -H "x-api-key: dev-admin-bootstrap-key" -H "Content-Type: application/json" \
      -d '{"trapId":"PIEGE_RODENT_01","deviceId":"ESP32_WROVER_EYA"}' \
      http://<your-trycloudflare-host>/api/ingest/gsm
    ```
  - Si `curl` renvoie une erreur `1016 Origin DNS error` ou `530`, relance `cloudflared` — le quick-tunnel a peut-être expiré ou changé.

- En cas de problème d'API (403, 401)
  - Vérifie `x-api-key` dans le sketch et la présence de la clé dans la table `ApiKey` (ou utilise la clé bootstrap `ADMIN_BOOTSTRAP_KEY` si configurée).
  - Regarde les logs du backend (terminal où `npm run dev` tourne) — le plugin d'auth retourne des erreurs explicites (`Missing X-API-Key`, `Invalid API key`, `Insufficient scope`).

- Conseils opérationnels
  - Ne laisse pas le terminal `cloudflared` fermé : l'URL change à chaque exécution. Pour des démonstrations répétées, crée un tunnel nommé via un compte Cloudflare.
  - Pour tester les SMS, assure‑toi que la SIM peut envoyer des SMS (forfaits/crédits) et que le numéro destinataire est correct.
  - Quand tu passes en production, remplace le quick-tunnel par un nom de domaine public ou un tunnel Cloudflare nommé et sécurise les clés API.

Si tu veux, j'intègre ces modifications dans un document de déploiement ou j'ajoute une checklist courte à la fin du guide — dis "checklist" et je la crée.

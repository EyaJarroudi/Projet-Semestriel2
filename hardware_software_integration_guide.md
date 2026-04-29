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

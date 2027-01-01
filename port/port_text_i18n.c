#include "port_text_i18n.h"

#include <string.h>

/* One row per English UI string, columns in PortTextLanguage order:
 * EN, FR, DE, ES, IT, RU. The source is UTF-8; the renderer maps it to the
 * game's charmap (see Port_Text_Utf8Next). Text is kept short: the
 * bottom-screen font is wide and chips are sized to their words. */
static const char* const kEntries[][PORT_TEXT_COUNT] = {
    { "AUTO", "AUTO", "AUTO", "AUTO", "AUTO", "АВТО" },
    { "BILINEAR", "BILINÉAIRE", "BILINEAR", "BILINEAL", "BILINEARE", "БИЛИНЕЙН." },
    { "PIXEL P.", "PIXEL P.", "PIXELG.", "PÍXEL EX.", "PIXEL P.", "ПИКСЕЛИ" },
    { "LOW", "BAS", "NIEDRIG", "BAJO", "BASSO", "НИЗК." },
    { "MED", "MOY", "MITTEL", "MEDIO", "MEDIO", "СРЕДН." },
    { "HIGH", "HAUT", "HOCH", "ALTO", "ALTO", "ВЫС." },
    { "FRAME", "CADRE", "RAHMEN", "MARCO", "CORNICE", "РАМКА" },
    { "GBA GRID", "GRILLE GBA", "GBA-RASTER", "REJILLA GBA", "GRIGLIA GBA", "СЕТКА GBA" },
    { "TURBO", "TURBO", "TURBO", "TURBO", "TURBO", "ТУРБО" },
    { "GAME", "JEU", "SPIEL", "JUEGO", "GIOCO", "ИГРА" },
    { "INTERFACE", "INTERFACE", "OBERFLÄCHE", "INTERFAZ", "INTERFACCIA", "ИНТЕРФЕЙС" },
    { "SYSTEM", "SYSTÈME", "SYSTEM", "SISTEMA", "SISTEMA", "СИСТЕМА" },
    { "LAYERS", "COUCHES", "EBENEN", "CAPAS", "LIVELLI", "СЛОИ" },
    { "DEPTH", "PROFONDEUR", "TIEFE", "PROFUNDIDAD", "PROFONDITÀ", "ГЛУБИНА" },
    { "THE 3D SLIDER CAN GIVE DEPTH TO THE", "LE CURSEUR 3D PEUT DONNER DU RELIEF", "DER 3D-REGLER KANN DER WELT BEIM SPIELEN", "EL REGULADOR 3D PUEDE DAR PROFUNDIDAD", "IL CURSORE 3D PUÒ DARE PROFONDITÀ AL", "ПОЛЗУНОК 3D МОЖЕТ ПРИДАТЬ МИРУ" },
    { "WORLD WHILE YOU PLAY. THE GAME WAS", "AU MONDE PENDANT LE JEU. LE JEU A ÉTÉ", "TIEFE GEBEN. DAS SPIEL WURDE FÜR FLACHES", "AL MUNDO MIENTRAS JUEGAS. EL JUEGO SE", "MONDO MENTRE GIOCHI. IL GIOCO È FATTO", "ГЛУБИНУ ВО ВРЕМЯ ИГРЫ. НО ИГРА" },
    { "DRAWN FOR FLAT 2D, SO SOME SCENES MAY", "DESSINÉ EN 2D, DONC CERTAINES SCÈNES", "2D GEZEICHNET, DARUM KÖNNEN EINIGE", "DIBUJÓ EN 2D, ASÍ QUE ALGUNAS ESCENAS", "IN 2D, QUINDI ALCUNE SCENE POSSONO", "РИСОВАЛАСЬ ПЛОСКОЙ, И В ЧАСТИ СЦЕН" },
    { "SHOW GRAPHIC ERRORS THAT ARE HARD TO", "PEUVENT AVOIR DES ERREURS GRAPHIQUES", "SZENEN GRAFIKFEHLER ZEIGEN, DIE SCHWER", "PUEDEN TENER ERRORES GRÁFICOS DIFÍCILES", "AVERE ERRORI GRAFICI DIFFICILI DA", "БЫВАЮТ ОШИБКИ ГРАФИКИ, КОТОРЫЕ ТРУДНО" },
    { "FIX. THE REST LOOKS GREAT.", "DIFFICILES À CORRIGER. LE RESTE EST BEAU.", "ZU BEHEBEN SIND. DER REST SIEHT TOLL AUS.", "DE ARREGLAR. LO DEMÁS QUEDA MUY BIEN.", "CORREGGERE. IL RESTO È MOLTO BELLO.", "ИСПРАВИТЬ. ОСТАЛЬНОЕ ВЫГЛЯДИТ ОТЛИЧНО." },
    { "TURN IT ON ANYWAY?", "L'ACTIVER QUAND MÊME ?", "TROTZDEM EINSCHALTEN?", "¿ACTIVARLO IGUALMENTE?", "ATTIVARLO COMUNQUE?", "ВСЁ РАВНО ВКЛЮЧИТЬ?" },
    { "(YOU CAN CHANGE IT IN OPTIONS)", "(MODIFIABLE DANS OPTIONS)", "(ÄNDERBAR UNTER OPTIONEN)", "(SE CAMBIA EN OPCIONES)", "(MODIFICABILE IN OPZIONI)", "(МЕНЯЕТСЯ В НАСТРОЙКАХ)" },
    { "QUEST", "QUÊTE", "QUEST", "MISIÓN", "MISSIONE", "ЗАДАНИЕ" },
    { "MAP", "CARTE", "KARTE", "MAPA", "MAPPA", "КАРТА" },
    { "ITEMS", "OBJETS", "ITEMS", "OBJETOS", "OGGETTI", "ВЕЩИ" },
    { "BACK", "RETOUR", "ZURÜCK", "ATRÁS", "INDIETRO", "НАЗАД" },
    { "CANCEL", "ANNULER", "ABBRECHEN", "CANCELAR", "ANNULLA", "ОТМЕНА" },
    { "LOAD", "CHARGER", "LADEN", "CARGAR", "CARICA", "ЗАГРУЗ." },
    { "TOP HUD", "HUD HAUT", "HUD OBEN", "HUD ARRIBA", "HUD ALTO", "HUD СВЕРХУ" },
    { "WIDESCREEN", "PANORAMIQUE", "BREITBILD", "PANTALLA ANCHA", "SCHERMO LARGO", "ШИРОКИЙ ЭКРАН" },
    { "FOLLOW CAM", "CAMÉRA SUIVI", "KAMERA FOLGT", "CÁMARA SIGUE", "CAMERA SEGUE", "КАМЕРА СЛЕД." },
    { "WINDCREST PINS", "REPÈRES VENT", "WINDMARKEN", "MARCAS DE VIENTO", "SEGNALI VENTO", "МЕТКИ ВЕТРА" },
    { "FLOOR AUTO RETURN", "RETOUR ÉTAGE AUTO", "ETAGE AUTO ZURÜCK", "VOLVER PISO AUTO", "PIANO AUTO INDIETRO", "АВТОВОЗВРАТ ЭТАЖА" },
    { "TURBO SPEED", "VITESSE TURBO", "TURBO-TEMPO", "VELOCIDAD TURBO", "VELOCITÀ TURBO", "СКОРОСТЬ ТУРБО" },
    { "MASTER VOLUME", "VOLUME GÉNÉRAL", "LAUTSTÄRKE", "VOLUMEN GENERAL", "VOLUME GENERALE", "ГРОМКОСТЬ" },
    { "AUTOSAVE", "SAUV. AUTO", "AUTOSAVE", "AUTOGUARDAR", "SALVA AUTO", "АВТОСОХР." },
    { "COLOR CORRECTION", "CORRECTION COULEUR", "FARBKORREKTUR", "CORRECCIÓN COLOR", "CORREZ. COLORE", "КОРРЕКЦИЯ ЦВЕТА" },
    { "SHOW FPS", "VOIR FPS", "FPS ZEIGEN", "VER FPS", "MOSTRA FPS", "ПОКАЗ FPS" },
    { "HOLD TO ADVANCE TEXT", "MAINTENIR: TEXTE SUIVANT", "HALTEN: TEXT WEITER", "MANTENER: AVANZAR TEXTO", "TIENI: AVANZA TESTO", "ДЕРЖАТЬ: ТЕКСТ ДАЛЬШЕ" },
    { "RANDOMIZER", "RANDOMISEUR", "RANDOMIZER", "RANDOMIZADOR", "RANDOMIZER", "РАНДОМАЙЗЕР" },
    { "PANEL BACKDROP", "FOND DU PANNEAU", "PANEL-HINTERGRUND", "FONDO DEL PANEL", "SFONDO PANNELLO", "ФОН ПАНЕЛИ" },
    { "SWAP SCREENS", "ÉCHANGER ÉCRANS", "SCREENS TAUSCHEN", "INTERCAMBIAR PANTALLAS", "SCAMBIA SCHERMI", "ПОМЕНЯТЬ ЭКРАНЫ" },
    { "ASPECT RATIO", "FORMAT IMAGE", "SEITENVERHÄLTNIS", "RELACIÓN ASPECTO", "FORMATO IMMAGINE", "ФОРМАТ КАДРА" },
    { "DISPLAY STYLE", "STYLE AFFICHAGE", "ANZEIGESTIL", "ESTILO IMAGEN", "STILE VISUALE", "СТИЛЬ КАРТИНКИ" },
    { "FRAMES", "IMAGES", "FRAMES", "FOTOGRAMAS", "FRAME", "КАДРЫ" },
    { "NEIGHBOURS", "SALLES VOIS", "NACHBARN", "SALA VECINA", "STANZE VIC.", "СОСЕДИ" },
    { "3D WORLD", "MONDE 3D", "3D-WELT", "MUNDO 3D", "MONDO 3D", "3D-МИР" },
    { "SHOW", "VOIR", "ZEIGEN", "VER", "MOSTRA", "ПОКАЗ." },
    { "HIDE", "CACHER", "VERBERGEN", "OCULTAR", "NASCONDI", "СКРЫТЬ" },
    { "ON", "OUI", "AN", "SÍ", "SÌ", "ВКЛ" },
    { "OFF", "NON", "AUS", "NO", "NO", "ВЫКЛ" },
    { "RESTART", "REDÉMARRER", "NEUSTART", "REINICIAR", "RIAVVIA", "ЗАНОВО" },
    { "ORIGINAL", "ORIGINAL", "ORIGINAL", "ORIGINAL", "ORIGINALE", "ОРИГИНАЛ" },
    { "PIXEL PERFECT", "PIXEL PARFAIT", "PIXELGENAU", "PÍXEL EXACTO", "PIXEL PERFETTO", "ТОЧНЫЕ ПИКС." },
    { "BLUR", "FLOU", "WEICH", "SUAVE", "SFUOCATO", "РАЗМЫТ." },
    { "PATTERN", "MOTIF", "MUSTER", "PATRÓN", "MOTIVO", "УЗОР" },
    { "CREAM", "CRÈME", "CREME", "CREMA", "CREMA", "КРЕМ" },
    { "DARK", "SOMBRE", "DUNKEL", "OSCURO", "SCURO", "ТЁМНЫЙ" },
    { "DIM", "TAMISÉ", "GEDIMMT", "TENUE", "SOFFUSO", "ТУСКЛЫЙ" },
    { "STONE", "PIERRE", "STEIN", "PIEDRA", "PIETRA", "КАМЕНЬ" },
    { "SLATE", "ARDOISE", "SCHIEFER", "PIZARRA", "ARDESIA", "СЛАНЕЦ" },
    { "NAVY", "MARINE", "MARINE", "MARINO", "BLU", "СИНИЙ" },
    { "LOCK 30", "FIXE 30", "FIX 30", "FIJO 30", "FISSO 30", "РОВНО 30" },
    { "NO SKIP", "SANS SAUT", "KEIN SKIP", "SIN SALTOS", "NO SALTI", "БЕЗ ПРОП." },
    { "SCREEN", "ÉCRAN", "BILDSCHIRM", "PANTALLA", "SCHERMO", "ЭКРАН" },
    { "GAMEPLAY", "JEU", "SPIEL", "JUEGO", "GIOCO", "ИГРА" },
    { "DEVELOPER", "DÉVELOPPEUR", "ENTWICKLER", "DESARROLLO", "SVILUPPO", "РАЗРАБОТКА" },
    { "OVERLAY", "SUPERPOSITION", "OVERLAY", "SUPERPOSICIÓN", "OVERLAY", "ОВЕРЛЕЙ" },
    { "UPDATE", "MISE À JOUR", "UPDATE", "ACTUALIZAR", "AGGIORNA", "ОБНОВИТЬ" },
    { "SETTINGS", "RÉGLAGES", "OPTIONEN", "AJUSTES", "OPZIONI", "НАСТР." },
    { "VERSION", "VERSION", "VERSION", "VERSIÓN", "VERSIONE", "ВЕРСИЯ" },
    { "MODEL", "MODÈLE", "MODELL", "MODELO", "MODELLO", "МОДЕЛЬ" },
    { "FPS NOW", "FPS ACTUEL", "FPS JETZT", "FPS AHORA", "FPS ORA", "FPS СЕЙЧАС" },
    { "FPS AVG", "FPS MOYEN", "FPS MITTEL", "FPS MEDIO", "FPS MEDI", "FPS СРЕДН." },
    { "AREA", "ZONE", "BEREICH", "ZONA", "AREA", "ЗОНА" },
    { "ROOM", "SALLE", "RAUM", "SALA", "STANZA", "МЕСТО" },
    { "WIDE", "LARGE", "BREIT", "ANCHO", "LARGO", "ШИР." },
    { "ONLY IN VIEW: ORIGINAL", "SEULEMENT VUE: ORIGINAL", "NUR ANSICHT: ORIGINAL", "SOLO EN VISTA: ORIGINAL", "SOLO VISTA: ORIGINALE", "ТОЛЬКО ВИД: ОРИГИНАЛ" },
    { "WIDE + AI", "LARGE + IA", "BREIT + KI", "ANCHO + IA", "LARGO + IA", "ШИР. + ИИ" },
    { "WIDE VIEW", "VUE LARGE", "BREITBILD", "VISTA ANCHA", "VISTA LARGA", "ШИРОКИЙ ВИД" },
    { "SOME SCENES HAVE NOTHING PAST THE", "CERTAINES SCÈNES N'ONT RIEN AU-DELÀ DES", "EINIGE SZENEN HABEN NICHTS JENSEITS DER",
      "ALGUNAS ESCENAS NO TIENEN NADA MÁS ALLÁ", "ALCUNE SCENE NON HANNO NULLA OLTRE I", "В НЕКОТОРЫХ СЦЕНАХ ЗА КРАЯМИ" },
    { "EDGES OF THE GBA SCREEN. NEW EDGES", "BORDS DE L'ÉCRAN GBA. DE NOUVEAUX BORDS", "GBA-BILDRÄNDER. DAFÜR WURDEN NEUE RÄNDER",
      "DE LOS BORDES DE LA PANTALLA GBA. PARA", "BORDI DELLO SCHERMO GBA. PER LORO SONO", "ЭКРАНА GBA НИЧЕГО НЕТ. НОВЫЕ КРАЯ" },
    { "WERE MADE FOR THEM WITH A GENERATIVE", "ONT ÉTÉ CRÉÉS PAR UNE IA GÉNÉRATIVE", "MIT EINER GENERATIVEN KI ERSTELLT,",
      "ELLAS SE CREARON BORDES NUEVOS CON UNA", "STATI CREATI NUOVI BORDI CON UN'IA", "ДЛЯ НИХ СДЕЛАЛ ГЕНЕРАТИВНЫЙ ИИ," },
    { "AI TO FILL THE WIDE SCREEN.", "POUR REMPLIR L'ÉCRAN LARGE.", "DAMIT SIE DEN BREITEN BILDSCHIRM FÜLLEN.",
      "IA GENERATIVA PARA LLENAR LA PANTALLA.", "GENERATIVA PER RIEMPIRE LO SCHERMO.", "ЧТОБЫ ЗАПОЛНИТЬ ШИРОКИЙ ЭКРАН." },
    { "SHOW THESE EDGES?", "AFFICHER CES BORDS ?", "DIESE RÄNDER ANZEIGEN?", "¿VER ESOS BORDES?", "MOSTRARE QUESTI BORDI?", "ПОКАЗЫВАТЬ ИХ?" },
    { "(YOU CAN CHANGE IT IN VIEW)", "(MODIFIABLE DANS VUE)", "(ÄNDERBAR UNTER ANSICHT)", "(SE CAMBIA EN VISTA)", "(MODIFICABILE IN VISTA)", "(МЕНЯЕТСЯ В ПУНКТЕ ВИД)" },
    { "YES", "OUI", "JA", "SÍ", "SÌ", "ДА" },
    { "NO", "NON", "NEIN", "NO", "NO", "НЕТ" },
    { "NATIVE", "NATIF", "NATIV", "NATIVO", "NATIVO", "РОДНОЙ" },
    { "LOAD LATEST DUMP?", "CHARGER LA DERNIÈRE COPIE ?", "NEUESTEN DUMP LADEN?", "¿CARGAR ÚLTIMO VOLCADO?", "CARICARE L'ULTIMO DUMP?", "ЗАГРУЗИТЬ ПОСЛЕДНИЙ ДАМП?" },
    { "THE LATEST DUMP IN THE", "LA DERNIÈRE COPIE DU", "DER NEUESTE DUMP IM", "EL ÚLTIMO VOLCADO DE LA", "L'ULTIMO DUMP NELLA", "ПОСЛЕДНИЙ ДАМП" },
    { "DUMPS FOLDER WILL REPLACE", "DOSSIER DUMPS REMPLACERA", "DUMPS-ORDNER ERSETZT", "CARPETA DUMPS REEMPLAZARÁ", "CARTELLA DUMPS SOSTITUIRÀ", "ИЗ ПАПКИ DUMPS ЗАМЕНИТ" },
    { "THE CURRENT GAME STATE.", "L'ÉTAT ACTUEL DU JEU.", "DEN AKTUELLEN SPIELSTAND.", "EL ESTADO ACTUAL DEL JUEGO.", "LO STATO ATTUALE DEL GIOCO.", "ТЕКУЩЕЕ СОСТОЯНИЕ ИГРЫ." },
    { "UNSAVED PROGRESS MAY BE LOST.", "PROGRESSION NON SAUVÉE PERDUE.", "UNGESPEICHERTES GEHT VERLOREN.", "SE PIERDE LO NO GUARDADO.", "PROGRESSI NON SALVATI PERSI.", "НЕСОХРАНЁННОЕ ПРОПАДЁТ." },
    { "THE GAME WILL RESTART.", "LE JEU VA REDÉMARRER.", "DAS SPIEL STARTET NEU.", "EL JUEGO SE REINICIARÁ.", "IL GIOCO VERRÀ RIAVVIATO.", "ИГРА ПЕРЕЗАПУСТИТСЯ." },
    { "THIS OPTION IS NOT", "CETTE OPTION N'EST PAS", "DIESE OPTION IST", "ESTA OPCIÓN AÚN NO", "QUESTA OPZIONE NON È", "ЭТА НАСТРОЙКА" },
    { "AVAILABLE YET.", "ENCORE DISPONIBLE.", "NOCH NICHT VERFÜGBAR.", "ESTÁ DISPONIBLE.", "ANCORA DISPONIBILE.", "ПОКА НЕДОСТУПНА." },
    { "DROP", "POSER", "ABLEGEN", "SOLTAR", "LASCIA", "БРОСИТЬ" },
    { "THROW", "LANCER", "WERFEN", "LANZAR", "LANCIA", "КИНУТЬ" },
    { "READ", "LIRE", "LESEN", "LEER", "LEGGI", "ЧИТАТЬ" },
    { "CHECK", "EXAMINER", "ANSEHEN", "MIRAR", "ESAMINA", "ОСМОТР" },
    { "OPEN", "OUVRIR", "ÖFFNEN", "ABRIR", "APRI", "ОТКР." },
    { "SPEAK", "PARLER", "SPRECHEN", "HABLAR", "PARLA", "ГОВОРИТЬ" },
    { "GRAB", "PRENDRE", "GREIFEN", "AGARRAR", "AFFERRA", "СХВАТ." },
    { "LIFT", "SOULEVER", "HEBEN", "LEVANTAR", "SOLLEVA", "ПОДНЯТЬ" },
    { "GROW", "GRANDIR", "WACHSEN", "CRECER", "INGRANDISCI", "РАСТИ" },
    { "SHRINK", "RÉTRÉCIR", "SCHRUMPFEN", "ENCOGER", "RIMPICCIOLISCI", "УМЕНЬШИТЬСЯ" },
    { "ROLL", "ROULER", "ROLLEN", "RODAR", "ROTOLA", "КУВЫРОК" },
    { "Deepwood Shrine", "Temple de la Forêt", "Wald-Schrein", "Sepulcro del bosque", "Tempietto della Foresta", "Святыня Леса" },
    { "Cave of Flames", "Grotte de Feu", "Höhle der Flamme", "Cueva de las llamas", "Grotta del Fuoco", "Пещера Огня" },
    { "Fortress of Winds", "Forteresse du Vent", "Tor des Windes", "Arco de los vientos", "Bastioni di Maestrale", "Крепость Ветров" },
    { "Temple of Droplets", "Temple de l'Eau", "Tempel des Tropfens", "Templo de las aguas", "Tempio delle Gocce", "Ледяной храм" },
    { "Palace of Winds", "Palais du Vent", "Palast des Windes", "Palacio de los vientos", "Palazzo dell'Aria", "Дворец Ветров" },
    { "Dark Hyrule Castle", "Château des Ténèbres", "Dunkles Schloss Hyrule", "Castillo de Hyrule tenebroso", "Castello di Hyrule nelle tenebre", "Замок Тьмы" },
    { "THE GAME SLOWS DOWN IF IT CANNOT KEEP UP", "LE JEU RALENTIT S'IL NE SUIT PAS", "DAS SPIEL WIRD LANGSAMER, WENN ES NICHT MITKOMMT", "EL JUEGO VA MÁS LENTO SI NO PUEDE MÁS", "IL GIOCO RALLENTA SE NON REGGE", "ИГРА ЗАМЕДЛИТСЯ, ЕСЛИ НЕ УСПЕВАЕТ" },
    { "30 FPS SHOWN, GAME AT FULL SPEED", "30 FPS AFFICHÉS, JEU À VITESSE NORMALE", "30 FPS ANGEZEIGT, SPIEL VOLLE GESCHWINDIGKEIT", "30 FPS MOSTRADOS, JUEGO A VELOCIDAD NORMAL", "30 FPS MOSTRATI, GIOCO A VELOCITÀ NORMALE", "30 FPS, ИГРА НА ПОЛНОЙ СКОРОСТИ" },
    { "CHANNEL", "CANAL", "KANAL", "CANAL", "CANALE", "КАНАЛ" },
    { "STABLE", "STABLE", "STABIL", "ESTABLE", "STABILE", "СТАБИЛ." },
    { "CHECK FOR UPDATE", "CHERCHER UNE MISE À JOUR", "NACH UPDATE SUCHEN", "BUSCAR ACTUALIZACIÓN", "CERCA AGGIORNAMENTI", "ПРОВЕРИТЬ ОБНОВЛЕНИЯ" },
    { "UNSAVED PROGRESS IS LOST", "PROGRESSION NON SAUVÉE PERDUE", "UNGESPEICHERTES GEHT VERLOREN", "SE PIERDE LO NO GUARDADO", "PROGRESSI NON SALVATI PERSI", "НЕСОХРАНЁННОЕ ПРОПАДЁТ" },
    { "PREV", "PRÉC.", "ZURÜCK", "ANT.", "PREC.", "НАЗАД" },
    { "NEXT", "SUIV.", "WEITER", "SIG.", "SUCC.", "ДАЛЬШЕ" },
    { "INSTALL UPDATE", "INSTALLER", "INSTALLIEREN", "INSTALAR", "INSTALLA", "УСТАНОВИТЬ" },
    { "PLEASE WAIT", "PATIENTEZ", "BITTE WARTEN", "ESPERA", "ATTENDI", "ПОДОЖДИ" },
    { "DOWNLOAD UPDATE", "TÉLÉCHARGER", "HERUNTERLADEN", "DESCARGAR", "SCARICA", "СКАЧАТЬ" },
    { "UPDATE INSTALLED", "MISE À JOUR INSTALLÉE", "UPDATE INSTALLIERT", "ACTUALIZACIÓN INSTALADA", "AGGIORNAMENTO INSTALLATO", "ОБНОВЛЕНИЕ УСТАНОВЛЕНО" },
    { "INSTALLED", "INSTALLÉE", "INSTALLIERT", "INSTALADA", "INSTALLATA", "УСТАНОВЛ." },
    { "SD CARD WRITE FAILED", "ÉCRITURE CARTE SD ÉCHOUÉE", "SD-SCHREIBFEHLER", "ERROR ESCRIBIENDO EN SD", "SCRITTURA SD FALLITA", "ОШИБКА ЗАПИСИ НА SD" },
    { "NO WI-FI CONNECTION", "PAS DE CONNEXION WI-FI", "KEINE WLAN-VERBINDUNG", "SIN CONEXIÓN WI-FI", "NESSUNA CONNESSIONE WI-FI", "НЕТ WI-FI" },
    { "TLS SERVICE FAILED", "SERVICE TLS ÉCHOUÉ", "TLS-DIENST FEHLGESCHLAGEN", "FALLÓ EL SERVICIO TLS", "SERVIZIO TLS FALLITO", "ОШИБКА СЛУЖБЫ TLS" },
    { "INVALID RELEASE DATA", "DONNÉES DE VERSION INVALIDES", "UNGÜLTIGE VERSIONSDATEN", "DATOS DE VERSIÓN NO VÁLIDOS", "DATI VERSIONE NON VALIDI", "НЕВЕРНЫЕ ДАННЫЕ ВЕРСИИ" },
    { "NO PRE-RELEASE AVAILABLE", "AUCUNE BÊTA DISPONIBLE", "KEINE BETA VERFÜGBAR", "NO HAY BETA DISPONIBLE", "NESSUNA BETA DISPONIBILE", "НЕТ БЕТА-ВЕРСИИ" },
    { "AUTO UPDATE", "MAJ AUTO", "AUTO-UPDATE", "AUTOACTUALIZAR", "AGG. AUTO", "АВТООБНОВЛ." },
    { "NEW VERSION:", "NOUVELLE VERSION :", "NEUE VERSION:", "NUEVA VERSIÓN:", "NUOVA VERSIONE:", "НОВАЯ ВЕРСИЯ:" },
    { "INSTALL IT NOW?", "L'INSTALLER MAINTENANT ?", "JETZT INSTALLIEREN?", "¿INSTALARLA AHORA?", "INSTALLARLA ORA?", "УСТАНОВИТЬ СЕЙЧАС?" },
    { "(OPTIONS -> UPDATES: AUTO UPDATE)", "(OPTIONS -> MISE À JOUR : MAJ AUTO)", "(OPTIONEN -> UPDATES: AUTO-UPDATE)", "(OPCIONES -> ACTUALIZAR: AUTOACTUALIZAR)", "(OPZIONI -> AGGIORNA: AGG. AUTO)", "(НАСТРОЙКИ -> ОБНОВЛЕНИЯ: АВТООБНОВЛ.)" },
    { "WHAT'S NEW", "NOUVEAUTÉS", "NEUERUNGEN", "NOVEDADES", "NOVITÀ", "ЧТО НОВОГО" },
    { "LATER", "PLUS TARD", "SPÄTER", "LUEGO", "DOPO", "ПОЗЖЕ" },
    { "INSTALL", "INSTALLER", "INSTALLIEREN", "INSTALAR", "INSTALLA", "УСТАНОВИТЬ" },
    { "UPDATING", "MISE À JOUR", "UPDATE LÄUFT", "ACTUALIZANDO", "AGGIORNAMENTO", "ОБНОВЛЕНИЕ" },
    { "DO NOT TURN THE CONSOLE OFF.", "N'ÉTEIGNEZ PAS LA CONSOLE.", "KONSOLE NICHT AUSSCHALTEN.", "NO APAGUES LA CONSOLA.", "NON SPEGNERE LA CONSOLE.", "НЕ ВЫКЛЮЧАЙ КОНСОЛЬ." },
    { "UPDATE FAILED", "ÉCHEC DE LA MISE À JOUR", "UPDATE FEHLGESCHLAGEN", "FALLÓ LA ACTUALIZACIÓN", "AGGIORNAMENTO FALLITO", "НЕ УДАЛОСЬ ОБНОВИТЬ" },
    { "THE GAME KEEPS RUNNING AS IT WAS.", "LE JEU RESTE INCHANGÉ.", "DAS SPIEL BLEIBT UNVERÄNDERT.", "EL JUEGO SIGUE COMO ESTABA.", "IL GIOCO RESTA COME ERA.", "ИГРА РАБОТАЕТ КАК РАНЬШЕ." },
    { "OK", "OK", "OK", "OK", "OK", "ОК" },
    { "CLOSE", "FERMER", "SCHLIESSEN", "CERRAR", "CHIUDI", "ЗАКРЫТЬ" },
    { "NO RELEASE AVAILABLE", "AUCUNE VERSION DISPONIBLE", "KEINE VERSION VERFÜGBAR", "NO HAY VERSIÓN DISPONIBLE", "NESSUNA VERSIONE DISPONIBILE", "НЕТ ДОСТУПНЫХ ВЕРСИЙ" },
    { "NO STABLE RELEASE AVAILABLE", "AUCUNE VERSION STABLE DISPONIBLE", "KEINE STABILE VERSION VERFÜGBAR", "NO HAY VERSIÓN ESTABLE DISPONIBLE", "NESSUNA VERSIONE STABILE DISPONIBILE", "НЕТ СТАБИЛЬНОЙ ВЕРСИИ" },
    { "RESTARTING THE GAME", "REDÉMARRAGE DU JEU", "SPIEL STARTET NEU", "REINICIANDO EL JUEGO", "RIAVVIO DEL GIOCO", "ПЕРЕЗАПУСК ИГРЫ" },
    { "UPDATE AVAILABLE", "MISE À JOUR DISPONIBLE", "UPDATE VERFÜGBAR", "ACTUALIZACIÓN DISPONIBLE", "AGGIORNAMENTO DISPONIBILE", "ЕСТЬ ОБНОВЛЕНИЕ" },
    { "YOU ARE UP TO DATE", "VOUS ÊTES À JOUR", "SIE SIND AKTUELL", "ESTÁS AL DÍA", "SEI AGGIORNATO", "НОВЕЕ ВЕРСИИ НЕТ" },
    { "NOT ENOUGH SD SPACE", "ESPACE SD INSUFFISANT", "NICHT GENUG SD-SPEICHER", "SD SIN ESPACIO SUFICIENTE", "SPAZIO SD INSUFFICIENTE", "МАЛО МЕСТА НА SD" },
    { "3DSX LAUNCH PATH UNKNOWN", "CHEMIN 3DSX INCONNU", "3DSX-PFAD UNBEKANNT", "RUTA 3DSX DESCONOCIDA", "PERCORSO 3DSX IGNOTO", "ПУТЬ К 3DSX НЕИЗВЕСТЕН" },
    { "CANNOT WRITE TO SD CARD", "ÉCRITURE SD IMPOSSIBLE", "SD NICHT BESCHREIBBAR", "NO SE PUEDE ESCRIBIR EN SD", "IMPOSSIBILE SCRIVERE SU SD", "НЕ УДАЁТСЯ ПИСАТЬ НА SD" },
    { "VERIFYING DOWNLOAD", "VÉRIFICATION", "DOWNLOAD WIRD GEPRÜFT", "VERIFICANDO DESCARGA", "VERIFICA DOWNLOAD", "ПРОВЕРКА ФАЙЛА" },
    { "DOWNLOAD CHECK FAILED", "VÉRIFICATION ÉCHOUÉE", "PRÜFUNG FEHLGESCHLAGEN", "FALLÓ LA VERIFICACIÓN", "VERIFICA FALLITA", "ФАЙЛ НЕ ПРОШЁЛ ПРОВЕРКУ" },
    { "INSTALLING UPDATE", "INSTALLATION EN COURS", "UPDATE WIRD INSTALLIERT", "INSTALANDO ACTUALIZACIÓN", "INSTALLAZIONE IN CORSO", "УСТАНОВКА" },
    { "INSTALLATION FAILED", "INSTALLATION ÉCHOUÉE", "INSTALLATION FEHLGESCHLAGEN", "FALLÓ LA INSTALACIÓN", "INSTALLAZIONE FALLITA", "НЕ УДАЛОСЬ УСТАНОВИТЬ" },
    { "UPDATE CANCELLED", "MISE À JOUR ANNULÉE", "UPDATE ABGEBROCHEN", "ACTUALIZACIÓN CANCELADA", "AGGIORNAMENTO ANNULLATO", "ОБНОВЛЕНИЕ ОТМЕНЕНО" },
    { "CONNECTION FAILED - RETRY", "CONNEXION ÉCHOUÉE - RÉESSAYER", "VERBINDUNG FEHLGESCHLAGEN - NOCHMAL", "CONEXIÓN FALLIDA - REINTENTA", "CONNESSIONE FALLITA - RIPROVA", "НЕТ СВЯЗИ - ПОВТОРИ" },
    { "DOWNLOADING UPDATE", "TÉLÉCHARGEMENT", "UPDATE WIRD GELADEN", "DESCARGANDO ACTUALIZACIÓN", "DOWNLOAD IN CORSO", "СКАЧИВАНИЕ" },
    { "CHECKING FOR UPDATES", "RECHERCHE EN COURS", "SUCHE NACH UPDATES", "BUSCANDO ACTUALIZACIONES", "RICERCA AGGIORNAMENTI", "ПОИСК ОБНОВЛЕНИЙ" },
    { "CANNOT START UPDATE", "IMPOSSIBLE DE LANCER", "UPDATE NICHT STARTBAR", "NO SE PUEDE INICIAR", "IMPOSSIBILE AVVIARE", "НЕ УДАЛОСЬ НАЧАТЬ" },
    { "CANNOT SAVE UPDATE CHANNEL", "CANAL NON SAUVEGARDÉ", "KANAL NICHT GESPEICHERT", "NO SE GUARDÓ EL CANAL", "CANALE NON SALVATO", "КАНАЛ НЕ СОХРАНЁН" },
    { "VIEW", "VUE", "ANSICHT", "VISTA", "VISTA", "ВИД" },
    { "STYLE", "STYLE", "STIL", "ESTILO", "STILE", "СТИЛЬ" },
    { "VOLUME", "VOLUME", "LAUTSTÄRKE", "VOLUMEN", "VOLUME", "ГРОМКОСТЬ" },
    { "WEB GUIDE", "GUIDE WEB", "WEB-GUIDE", "GUÍA WEB", "GUIDA WEB", "ВЕБ-ГИД" },
    { "HOLD TEXT", "TEXTE VITE", "TEXT HALTEN", "TEXTO VELOZ", "TIENI TESTO", "БЫСТР.ТЕКСТ" },
    { "MAP FOLLOW", "SUIVI CARTE", "KARTE FOLGT", "SEGUIR MAPA", "SEGUI MAPPA", "КАРТА СЛЕД." },
    { "CREST PINS", "REPÈRES", "MARKEN", "MARCAS", "SEGNALI", "МЕТКИ" },
    { "FLOOR BACK", "RETOUR ÉT.", "ETAGE ZUR.", "VOLVER PISO", "TORNA PIANO", "ВОЗВР.ЭТАЖА" },
    { "COLOURS", "COULEURS", "FARBEN", "COLORES", "COLORI", "ЦВЕТА" },
    { "THEME", "THÈME", "DESIGN", "TEMA", "TEMA", "ТЕМА" },
    { "TABS", "ONGLETS", "REITER", "PESTAÑAS", "SCHEDE", "ВКЛАДКИ" },
    { "TOP", "HAUT", "OBEN", "ARRIBA", "ALTO", "СВЕРХУ" },
    { "BOTTOM", "BAS", "UNTEN", "ABAJO", "BASSO", "СНИЗУ" },
    { "UPDATES", "MISES À JOUR", "UPDATES", "ACTUALIZACIONES", "AGGIORNAMENTI", "ОБНОВЛЕНИЯ" },
    { "NEW VERSION", "NOUVELLE VERSION", "NEUE VERSION", "NUEVA VERSIÓN", "NUOVA VERSIONE", "НОВАЯ ВЕРСИЯ" },
    { "+ BETAS", "+ BÊTAS", "+ BETAS", "+ BETAS", "+ BETA", "+ БЕТЫ" },
    { "PARCHMENT", "PARCHEMIN", "PERGAMENT", "PERGAMINO", "PERGAMENA", "ПЕРГАМЕНТ" },
    { "NIGHT GOLD", "OR NOCTURNE", "NACHTGOLD", "ORO NOCHE", "ORO NOTTE", "НОЧЬ,ЗОЛОТО" },
    { "FOREST", "FORÊT", "WALD", "BOSQUE", "FORESTA", "ЛЕС" },
    { "PAUSE", "PAUSE", "PAUSE", "PAUSA", "PAUSA", "ПАУЗА" },
    { "PAUSE NIGHT", "PAUSE NUIT", "PAUSE NACHT", "PAUSA NOCHE", "PAUSA NOTTE", "ПАУЗА НОЧЬ" },
    { "DIALOGUE", "DIALOGUE", "DIALOG", "DIÁLOGO", "DIALOGO", "ДИАЛОГ" },
    { "NONE", "AUCUNE", "KEINE", "NINGUNA", "NESSUNA", "НЕТ" },
    { "RELEASE", "VERSION", "VERSION", "VERSIÓN", "VERSIONE", "ВЕРСИЯ" },
    { "STATUS", "ÉTAT", "STATUS", "ESTADO", "STATO", "СТАТУС" },
    { "+ NEW STATE", "+ NOUVEAU", "+ NEU", "+ NUEVO", "+ NUOVO", "+ НОВОЕ" },
    { "STATE", "ÉTAT", "STAND", "ESTADO", "STATO", "СОХР." },
    { "STATES", "ÉTATS", "STÄNDE", "ESTADOS", "STATI", "СОХР." },
    { "NO SAVE STATES YET", "AUCUN ÉTAT SAUVEGARDÉ", "NOCH KEINE SPIELSTÄNDE", "AÚN NO HAY ESTADOS", "NESSUNO STATO SALVATO", "СОХРАНЕНИЙ ПОКА НЕТ" },
    { "+ NEW STATE SAVES ONE", "+ NOUVEAU POUR EN SAUVER UN", "+ NEU SPEICHERT EINEN", "+ NUEVO GUARDA UNO", "+ NUOVO NE SALVA UNO", "СОЗДАЙ КНОПКОЙ + НОВОЕ" },
    { "LOAD A GAME TO SAVE ONE", "CHARGEZ UNE PARTIE", "SPIEL LADEN ZUM SPEICHERN", "CARGA UNA PARTIDA", "CARICA UNA PARTITA", "СНАЧАЛА ЗАГРУЗИ ИГРУ" },
    { "NO PICTURE", "SANS IMAGE", "KEIN BILD", "SIN IMAGEN", "NESSUN'IMMAGINE", "НЕТ КАРТИНКИ" },
    { "ANOTHER BUILD:", "AUTRE VERSION :", "ANDERER BUILD:", "OTRA VERSIÓN:", "ALTRA VERSIONE:", "ДРУГАЯ СБОРКА:" },
    { "CANNOT LOAD", "CHARGEMENT IMPOSSIBLE", "LADEN NICHT MÖGLICH", "NO SE PUEDE CARGAR", "IMPOSSIBILE CARICARE", "НЕ ЗАГРУЗИТЬ" },
    { "SAVE OVER", "ÉCRASER", "ÜBERSCHR.", "SOBREESCR.", "SOVRASCRIVI", "ЗАМЕНИТЬ" },
    { "DELETE", "SUPPRIMER", "LÖSCHEN", "BORRAR", "ELIMINA", "УДАЛИТЬ" },
    { "SURE?", "SÛR ?", "SICHER?", "¿SEGURO?", "SICURO?", "ТОЧНО?" },
    { "TAP TWICE TO CONFIRM", "TOUCHER 2 FOIS POUR CONFIRMER", "ZWEIMAL TIPPEN ZUM BESTÄTIGEN", "TOCA DOS VECES PARA CONFIRMAR", "TOCCA DUE VOLTE PER CONFERMARE", "НАЖМИ ДВАЖДЫ ДЛЯ ПОДТВЕРЖДЕНИЯ" },
    { "LOAD A GAME FIRST", "CHARGEZ D'ABORD UNE PARTIE", "ZUERST SPIEL LADEN", "CARGA PRIMERO UNA PARTIDA", "CARICA PRIMA UNA PARTITA", "СНАЧАЛА ЗАГРУЗИ ИГРУ" },
    { "SAVING STATE", "SAUVEGARDE...", "SPEICHERE...", "GUARDANDO...", "SALVATAGGIO...", "СОХРАНЕНИЕ..." },
    { "LOADING STATE", "CHARGEMENT...", "LADE...", "CARGANDO...", "CARICAMENTO...", "ЗАГРУЗКА..." },
    { "DELETING STATE", "SUPPRESSION...", "LÖSCHE...", "BORRANDO...", "ELIMINAZIONE...", "УДАЛЕНИЕ..." },
    { "AVAILABLE ONCE A GAME IS LOADED", "DISPONIBLE QUAND UNE PARTIE EST CHARGÉE", "VERFÜGBAR, SOBALD EIN SPIEL GELADEN IST", "DISPONIBLE AL CARGAR UNA PARTIDA", "DISPONIBILE A PARTITA CARICATA", "ДОСТУПНО, КОГДА ИГРА ЗАГРУЖЕНА" },
    { "OPTIONS AND DEBUG WORK NOW", "OPTIONS ET DEBUG ACTIFS", "OPTIONEN UND DEBUG GEHEN", "OPCIONES Y DEBUG FUNCIONAN", "OPZIONI E DEBUG ATTIVE", "НАСТРОЙКИ УЖЕ РАБОТАЮТ" },
    { "MINISH CAP 3DS BY TINAUT1986", "MINISH CAP 3DS PAR TINAUT1986", "MINISH CAP 3DS VON TINAUT1986", "MINISH CAP 3DS POR TINAUT1986", "MINISH CAP 3DS DI TINAUT1986", "MINISH CAP 3DS ОТ TINAUT1986" },
    { "NO MAP YET", "PAS DE CARTE", "NOCH KEINE KARTE", "AÚN SIN MAPA", "NESSUNA MAPPA", "КАРТЫ ПОКА НЕТ" },
    { "FIND THE HYRULE MAP", "TROUVEZ LA CARTE D'HYRULE", "FINDE DIE HYRULE-KARTE", "BUSCA EL MAPA DE HYRULE", "TROVA LA MAPPA DI HYRULE", "НАЙДИ КАРТУ ХАЙРУЛА" },
    { "DOWNLOAD AND INSTALL THIS VERSION?", "TÉLÉCHARGER ET INSTALLER ?", "DIESE VERSION LADEN UND INSTALLIEREN?", "¿DESCARGAR E INSTALAR ESTA VERSIÓN?", "SCARICARE E INSTALLARE?", "СКАЧАТЬ И УСТАНОВИТЬ ЭТУ ВЕРСИЮ?" },
    { "PRESS CHECK TO LOOK FOR A NEW VERSION", "APPUYEZ SUR CHERCHER POUR TROUVER UNE VERSION", "PRÜFEN DRÜCKEN FÜR NEUE VERSION", "PULSA BUSCAR PARA NUEVA VERSIÓN", "PREMI CERCA PER NUOVA VERSIONE", "НАЖМИ, ЧТОБЫ ПОИСКАТЬ НОВУЮ ВЕРСИЮ" },
    { "TAP RELEASE FOR THE CHANGELOG", "TOUCHEZ LA VERSION POUR LES NOTES", "VERSION ANTIPPEN FÜR NOTIZEN", "TOCA LA VERSIÓN PARA LAS NOTAS", "TOCCA LA VERSIONE PER LE NOTE", "НАЖМИ НА ВЕРСИЮ: СПИСОК ПРАВОК" },
    { "CHANGELOG", "NOTES", "ÄNDERUNGEN", "NOVEDADES", "NOVITÀ", "ИЗМЕНЕНИЯ" },
    { "PAGE", "PAGE", "SEITE", "PÁGINA", "PAGINA", "СТР." },
    { "OF", "SUR", "VON", "DE", "DI", "ИЗ" },
    { "MEM DUMP", "COPIE MÉMOIRE", "SPEICHERABBILD", "VOLCADO MEMORIA", "DUMP MEMORIA", "ДАМП ПАМЯТИ" },
    { "LOAD STATE", "CHARGER ÉTAT", "STATUS LADEN", "CARGAR ESTADO", "CARICA STATO", "ЗАГР. ДАМП" },
    { "DONE", "FAIT", "FERTIG", "HECHO", "FATTO", "ГОТОВО" },
    { "WRITE", "ÉCRIRE", "SCHREIBEN", "ESCRIBIR", "SCRIVI", "ЗАПИСАТЬ" },
    { "THE LATEST DUMP IN THE DUMPS FOLDER", "LA DERNIÈRE COPIE DU DOSSIER DUMPS", "DER NEUESTE DUMP IM DUMPS-ORDNER", "EL ÚLTIMO VOLCADO DE LA CARPETA DUMPS", "L'ULTIMO DUMP NELLA CARTELLA DUMPS", "ПОСЛЕДНИЙ ДАМП ИЗ ПАПКИ DUMPS" },
    { "WILL REPLACE THE CURRENT GAME STATE.", "REMPLACERA L'ÉTAT ACTUEL DU JEU.", "ERSETZT DEN AKTUELLEN SPIELSTAND.", "REEMPLAZARÁ EL ESTADO ACTUAL DEL JUEGO.", "SOSTITUIRÀ LO STATO ATTUALE DEL GIOCO.", "ЗАМЕНИТ ТЕКУЩЕЕ СОСТОЯНИЕ ИГРЫ." },
    { "SAVES FROM THE MINISH CAP 3DS FOUND", "SAUVEGARDES DE THE MINISH CAP 3DS TROUVÉES", "SPIELSTÄNDE VON THE MINISH CAP 3DS GEFUNDEN", "HAY PARTIDAS DE THE MINISH CAP 3DS", "TROVATI SALVATAGGI DI THE MINISH CAP 3DS", "НАЙДЕНЫ СОХРАНЕНИЯ THE MINISH CAP 3DS" },
    { "COPY THEM TO THIS APP?", "LES COPIER DANS CETTE APPLI ?", "IN DIESE APP KOPIEREN?", "¿COPIARLAS A ESTA APP?", "COPIARLI IN QUESTA APP?", "СКОПИРОВАТЬ ИХ СЮДА?" },
    { "THE ORIGINAL APP KEEPS ITS OWN.", "L'APPLI D'ORIGINE GARDE LES SIENNES.", "DIE ORIGINAL-APP BEHÄLT IHRE.", "LA APP ORIGINAL CONSERVA LAS SUYAS.", "L'APP ORIGINALE TIENE I SUOI.", "В СТАРОМ ПОРТЕ ОНИ ТОЖЕ ОСТАНУТСЯ." },
    { "A: COPY", "A: COPIER", "A: KOPIEREN", "A: COPIAR", "A: COPIA", "A: КОПИЯ" },
    { "B: SKIP", "B: IGNORER", "B: ÜBERSPRINGEN", "B: OMITIR", "B: SALTA", "B: ПРОПУСК" },
    { "SAVES COPIED", "SAUVEGARDES COPIÉES", "SPIELSTÄNDE KOPIERT", "PARTIDAS COPIADAS", "SALVATAGGI COPIATI", "СКОПИРОВАНО" },
    { "COPY FAILED", "ÉCHEC DE LA COPIE", "KOPIEREN FEHLGESCHLAGEN", "NO SE PUDO COPIAR", "COPIA NON RIUSCITA", "НЕ СКОПИРОВАНО" },
    { "GAME BOY ADVANCE SAVES FOUND", "SAUVEGARDES GAME BOY ADVANCE TROUVÉES", "GAME-BOY-ADVANCE-SPIELSTÄNDE GEFUNDEN", "HAY PARTIDAS DE GAME BOY ADVANCE", "TROVATI SALVATAGGI GAME BOY ADVANCE", "НАЙДЕНЫ СОХРАНЕНИЯ GAME BOY ADVANCE" },
    { "WHICH ONE DO YOU WANT TO COPY HERE?", "LAQUELLE VOULEZ-VOUS COPIER ICI ?", "WELCHEN MÖCHTEST DU HIERHER KOPIEREN?", "¿CUÁL QUIERES COPIAR AQUÍ?", "QUALE VUOI COPIARE QUI?", "КАКОЕ СКОПИРОВАТЬ СЮДА?" },
    { "THE GBA GAME KEEPS ITS OWN.", "LE JEU GBA GARDE LA SIENNE.", "DAS GBA-SPIEL BEHÄLT SEINEN.", "EL JUEGO DE GBA CONSERVA LA SUYA.", "IL GIOCO GBA TIENE IL SUO.", "В ИГРЕ ДЛЯ GBA ОНО ТОЖЕ ОСТАНЕТСЯ." },
    { "COPY IT TO WHICH SLOT?", "DANS QUEL EMPLACEMENT LA COPIER ?", "IN WELCHEN PLATZ KOPIEREN?", "¿A QUÉ RANURA LA COPIO?", "IN QUALE SPAZIO COPIARLO?", "В КАКУЮ ЯЧЕЙКУ СКОПИРОВАТЬ?" },
    { "EMPTY", "VIDE", "LEER", "VACÍA", "VUOTO", "ПУСТО" },
    { "REPLACE THIS SAVE?", "REMPLACER CETTE SAUVEGARDE ?", "DIESEN SPIELSTAND ERSETZEN?", "¿REEMPLAZAR ESTA PARTIDA?", "SOSTITUIRE QUESTO SALVATAGGIO?", "ЗАМЕНИТЬ ЭТО СОХРАНЕНИЕ?" },
    { "A COPY OF YOUR SAVES IS KEPT FIRST.", "UNE COPIE DE VOS SAUVEGARDES EST FAITE AVANT.", "VORHER WIRD EINE KOPIE DEINER SPIELSTÄNDE ANGELEGT.", "ANTES SE GUARDA UNA COPIA DE TUS PARTIDAS.", "PRIMA SI FA UNA COPIA DEI TUOI SALVATAGGI.", "СНАЧАЛА СОХРАНИТСЯ КОПИЯ ВАШИХ СОХРАНЕНИЙ." },
    { "A: CHOOSE", "A: CHOISIR", "A: WÄHLEN", "A: ELEGIR", "A: SCEGLI", "A: ВЫБРАТЬ" },
    { "A: REPLACE", "A: REMPLACER", "A: ERSETZEN", "A: REEMPLAZAR", "A: SOSTITUISCI", "A: ЗАМЕНИТЬ" },
    { "A: CONTINUE", "A: CONTINUER", "A: WEITER", "A: CONTINUAR", "A: CONTINUA", "A: ДАЛЬШЕ" },
    { "B: BACK", "B: RETOUR", "B: ZURÜCK", "B: ATRÁS", "B: INDIETRO", "B: НАЗАД" },
    { "SAVE COPIED", "SAUVEGARDE COPIÉE", "SPIELSTAND KOPIERT", "PARTIDA COPIADA", "SALVATAGGIO COPIATO", "СОХРАНЕНИЕ СКОПИРОВАНО" },
    { "NO SAVE TO COPY", "AUCUNE SAUVEGARDE À COPIER", "KEIN SPIELSTAND ZUM KOPIEREN", "NO HAY PARTIDA QUE COPIAR", "NESSUN SALVATAGGIO DA COPIARE", "НЕЧЕГО КОПИРОВАТЬ" },
    { "IMPORT GBA SAVE", "IMPORTER SAUV. GBA", "GBA-STAND IMPORT", "IMPORTAR PARTIDA GBA", "IMPORTA SALV. GBA", "ИМПОРТ ИЗ GBA" },
    { "AT THE NEXT START", "AU PROCHAIN DÉMARRAGE", "BEIM NÄCHSTEN START", "AL PRÓXIMO INICIO", "AL PROSSIMO AVVIO", "ПРИ СЛЕД. ЗАПУСКЕ" },
    { "ERROR", "ERREUR", "FEHLER", "ERROR", "ERRORE", "ОШИБКА" },
    { "PRESS START TO EXIT.", "START POUR QUITTER.", "START ZUM BEENDEN.", "PULSA START PARA SALIR.", "PREMI START PER USCIRE.", "START - ВЫХОД." },
    { "STORAGE ERROR", "ERREUR DE STOCKAGE", "SPEICHERFEHLER", "ERROR DE ALMACENAMIENTO", "ERRORE DI ARCHIVIAZIONE", "ОШИБКА ПАМЯТИ" },
    { "COULD NOT OPEN THIS FOLDER:", "IMPOSSIBLE D'OUVRIR CE DOSSIER :", "DIESER ORDNER LÄSST SICH NICHT ÖFFNEN:", "NO SE PUDO ABRIR ESTA CARPETA:", "IMPOSSIBILE APRIRE QUESTA CARTELLA:", "НЕ УДАЛОСЬ ОТКРЫТЬ ПАПКУ:" },
    { "ROM NOT FOUND", "ROM INTROUVABLE", "ROM NICHT GEFUNDEN", "NO SE ENCUENTRA LA ROM", "ROM NON TROVATA", "ROM НЕ НАЙДЕН" },
    { "UNSUPPORTED ROM", "ROM NON PRISE EN CHARGE", "NICHT UNTERSTÜTZTE ROM", "ROM NO COMPATIBLE", "ROM NON SUPPORTATA", "ROM НЕ ПОДХОДИТ" },
    { "ROM ERROR", "ERREUR DE ROM", "ROM-FEHLER", "ERROR DE ROM", "ERRORE ROM", "ОШИБКА ROM" },
    { "COPY YOUR CLEAN USA OR EUROPE ROM TO:", "COPIEZ VOTRE ROM PROPRE USA OU EUROPE DANS :", "KOPIERE DEINE SAUBERE USA- ODER EUROPA-ROM NACH:", "COPIA TU ROM LIMPIA DE USA O EUROPA EN:", "COPIA LA TUA ROM PULITA USA O EUROPA IN:", "СКОПИРУЙ ROM (США ИЛИ ЕВРОПА) В ПАПКУ:" },
    { "THE ORIGINAL PORT'S FOLDER WORKS TOO:", "LE DOSSIER DU PORT D'ORIGINE CONVIENT AUSSI :", "DER ORDNER DES ORIGINAL-PORTS GEHT AUCH:", "TAMBIÉN VALE LA CARPETA DEL PORT ORIGINAL:", "VA BENE ANCHE LA CARTELLA DEL PORT ORIGINALE:", "ПАПКА СТАРОГО ПОРТА ТОЖЕ ПОДОЙДЁТ:" },
    { "ANY .GBA FILENAME IS ACCEPTED.", "N'IMPORTE QUEL NOM DE FICHIER .GBA CONVIENT.", "JEDER .GBA-DATEINAME WIRD AKZEPTIERT.", "VALE CUALQUIER NOMBRE DE ARCHIVO .GBA.", "QUALSIASI NOME DI FILE .GBA VA BENE.", "ИМЯ ФАЙЛА .GBA ЛЮБОЕ." },
    { "EXPECTED SHA-1:", "SHA-1 ATTENDU :", "ERWARTETER SHA-1:", "SHA-1 ESPERADO:", "SHA-1 PREVISTO:", "НУЖНЫЙ SHA-1:" },
    { "EUROPE:", "EUROPE :", "EUROPA:", "EUROPA:", "EUROPA:", "ЕВРОПА:" },
    { "NONE OF THE .GBA FILES IS A SUPPORTED USA (BZME) OR EUROPE (BZMP) ROM.", "AUCUN FICHIER .GBA N'EST UNE ROM USA (BZME) OU EUROPE (BZMP) PRISE EN CHARGE.", "KEINE .GBA-DATEI IST EINE UNTERSTÜTZTE USA- (BZME) ODER EUROPA-ROM (BZMP).", "NINGÚN ARCHIVO .GBA ES UNA ROM COMPATIBLE DE USA (BZME) O EUROPA (BZMP).", "NESSUN FILE .GBA È UNA ROM USA (BZME) O EUROPA (BZMP) SUPPORTATA.", "СРЕДИ ФАЙЛОВ .GBA НЕТ ПОДХОДЯЩЕГО ROM: США (BZME) ИЛИ ЕВРОПА (BZMP)." },
    { "FOLDERS SEARCHED:", "DOSSIERS EXAMINÉS :", "DURCHSUCHTE ORDNER:", "CARPETAS REVISADAS:", "CARTELLE CONTROLLATE:", "ПРОВЕРЕНЫ ПАПКИ:" },
    { "COULD NOT OPEN THE SELECTED .GBA FILE.", "IMPOSSIBLE D'OUVRIR LE FICHIER .GBA CHOISI.", "DIE GEWÄHLTE .GBA-DATEI LÄSST SICH NICHT ÖFFNEN.", "NO SE PUDO ABRIR EL ARCHIVO .GBA ELEGIDO.", "IMPOSSIBILE APRIRE IL FILE .GBA SCELTO.", "НЕ УДАЛОСЬ ОТКРЫТЬ ВЫБРАННЫЙ ФАЙЛ .GBA." },
    { "THIS OPTION IS NOT AVAILABLE YET.", "CETTE OPTION N'EST PAS ENCORE DISPONIBLE.", "DIESE OPTION IST NOCH NICHT VERFÜGBAR.", "ESTA OPCIÓN AÚN NO ESTÁ DISPONIBLE.", "QUESTA OPZIONE NON È ANCORA DISPONIBILE.", "ЭТА НАСТРОЙКА ПОКА НЕДОСТУПНА." },
    { "TURBO BUTTON", "BOUTON TURBO", "TURBO-TASTE", "BOTÓN TURBO", "TASTO TURBO", "КНОПКА ТУРБО" },
    { "USE IT WITH", "UTILISER AVEC", "BENUTZEN MIT", "SE USA CON", "SI USA CON", "ИСПОЛЬЗУЙТЕ" },
    { "TURBO BUTTON IN USE", "BOUTON TURBO UTILISÉ", "TURBO-TASTE BELEGT", "BOTÓN TURBO EN USO", "TASTO TURBO IN USO", "КНОПКА ТУРБО ЗАНЯТА" },
    { "TURBO MODE", "MODE TURBO", "TURBO-MODUS", "MODO TURBO", "MODO TURBO", "РЕЖИМ ТУРБО" },
    { "HOLD", "MAINTENIR", "HALTEN", "MANTENER", "TIENI", "ДЕРЖАТЬ" },
    { "TOGGLE", "BASCULE", "UMSCHALTEN", "ALTERNAR", "ALTERNA", "НАЖАТЬ" },
    { "MODE", "MODE", "MODUS", "MODO", "MODO", "РЕЖИМ" },
    { "BRIGHTNESS", "LUMINOSITÉ", "HELLIGKEIT", "BRILLO", "LUMINOSITÀ", "ЯРКОСТЬ" },
    { "CONTRAST", "CONTRASTE", "KONTRAST", "CONTRASTE", "CONTRASTO", "КОНТРАСТ" },
    { "SATURATION", "SATURATION", "SÄTTIGUNG", "SATURACIÓN", "SATURAZIONE", "НАСЫЩЕНН." },
    { "GAMMA", "GAMMA", "GAMMA", "GAMMA", "GAMMA", "ГАММА" },
    { "GBA", "GBA", "GBA", "GBA", "GBA", "GBA" },
    { "CUSTOM", "PERSO.", "EIGENE", "PROPIA", "PERS.", "СВОЙ" },
    { "VIVID", "VIF", "LEBENDIG", "VÍVIDO", "VIVIDO", "ЯРКИЙ" },
    { "PREVIEW", "APERÇU", "VORSCHAU", "VISTA PREVIA", "ANTEPRIMA", "ПРОСМОТР" },
    { "SHADOWS", "OMBRES", "SCHATTEN", "SOMBRAS", "OMBRE", "ТЕНИ" },
    { "MIDTONES", "TONS MOYENS", "MITTELTÖNE", "TONOS MEDIOS", "MEZZITONI", "СРЕДН. ТОНА" },
    { "CLOSE WITH X OR A TAP OUTSIDE", "FERMER PAR X OU DEHORS", "MIT X ODER AUSSEN SCHLIESSEN", "CIERRA CON X O FUERA", "CHIUDI CON X O FUORI", "ЗАКРЫТЬ: X ИЛИ КАСАНИЕ СНАРУЖИ" },
    { "VIVID IS A FIXED PRESET", "VIF EST UN RÉGLAGE FIXE", "LEBENDIG IST EIN FESTES PRESET", "VÍVIDO ES UN AJUSTE FIJO", "VIVIDO È UN PRESET FISSO", "ЯРКИЙ - ГОТОВЫЙ НАБОР" },
    { "THE GAME'S RAW COLOURS", "LES COULEURS BRUTES DU JEU", "DIE ROHEN FARBEN DES SPIELS", "LOS COLORES SIN TOCAR DEL JUEGO", "I COLORI ORIGINALI DEL GIOCO", "ИСХОДНЫЕ ЦВЕТА ИГРЫ" },
};

#define ENTRY_COUNT ((int)(sizeof(kEntries) / sizeof(kEntries[0])))

/* Written by the main thread when the snapshot is built, read by the
 * bottom-screen and updater threads; a single byte, so a stale read only
 * means one frame of the previous language. */
static volatile uint8_t sLanguage = PORT_TEXT_EN;
static volatile uint8_t sRussianRom;

void Port_Text_SetRussianRom(int russian) {
    sRussianRom = russian != 0;
}

int Port_Text_IsRussianRom(void) {
    return sRussianRom;
}

void Port_Text_SetLanguage(int publicLanguage) {
    /* include/main.h: JP=0, EN=1, FR=2, DE=3, ES=4, IT=5. */
    PortTextLanguage lang = PORT_TEXT_EN;
    if (publicLanguage >= 2 && publicLanguage <= 5) {
        lang = (PortTextLanguage)(publicLanguage - 1);
    } else if (sRussianRom) {
        lang = PORT_TEXT_RU;
    }
    sLanguage = (uint8_t)lang;
}

PortTextLanguage Port_Text_GetLanguage(void) {
    return (PortTextLanguage)sLanguage;
}

const char* Port_Text_TrFor(PortTextLanguage lang, const char* english) {
    if (english == NULL || lang <= PORT_TEXT_EN || lang >= PORT_TEXT_COUNT) {
        return english;
    }
    for (int i = 0; i < ENTRY_COUNT; i++) {
        const char* key = kEntries[i][PORT_TEXT_EN];
        if (key[0] == english[0] && strcmp(key, english) == 0) {
            return kEntries[i][lang];
        }
    }
    return english;
}

const char* Port_Text_Tr(const char* english) {
    return Port_Text_TrFor((PortTextLanguage)sLanguage, english);
}

int Port_Text_EntryCount(void) {
    return ENTRY_COUNT;
}

const char* Port_Text_EntryAt(int index, PortTextLanguage lang) {
    if (index < 0 || index >= ENTRY_COUNT || lang < 0 || lang >= PORT_TEXT_COUNT) {
        return NULL;
    }
    return kEntries[index][lang];
}

uint8_t Port_Text_Utf8Next(const char** p) {
    const uint8_t* s = (const uint8_t*)*p;
    uint32_t cp;
    if (s[0] < 0x80) {
        if (s[0] != 0) {
            (*p)++;
        }
        return s[0];
    }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        cp = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        *p += 2;
        if (cp >= 0x410 && cp <= 0x44F) {
            return (uint8_t)(PORT_TEXT_CYRILLIC_FIRST + ((cp - 0x410) & 0x1F)); /* one case, as the 5x7 font */
        }
        if (cp == 0x401 || cp == 0x451) {
            return PORT_TEXT_CYRILLIC_YO;
        }
        return cp < 0x100 ? (uint8_t)cp : (uint8_t)'?';
    }
    /* 3/4-byte sequences and stray bytes: skip the lead and its
     * continuation bytes, draw one '?'. */
    (*p)++;
    while ((**(const uint8_t**)p & 0xC0) == 0x80) {
        (*p)++;
    }
    return (uint8_t)'?';
}

char Port_Text_BaseLetter(uint8_t code) {
    static const char kLatin1Base[64] = {
        /* 0xC0 */ 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'C', 'E', 'E', 'E', 'E', 'I', 'I', 'I', 'I',
        /* 0xD0 */ 'D', 'N', 'O', 'O', 'O', 'O', 'O', 0,   'O', 'U', 'U', 'U', 'U', 'Y', 0,   0,
        /* 0xE0 */ 'a', 'a', 'a', 'a', 'a', 'a', 'a', 'c', 'e', 'e', 'e', 'e', 'i', 'i', 'i', 'i',
        /* 0xF0 */ 'd', 'n', 'o', 'o', 'o', 'o', 'o', 0,   'o', 'u', 'u', 'u', 'u', 'y', 0,   'y',
    };
    if (code >= 0xC0) {
        return kLatin1Base[code - 0xC0];
    }
    return 0;
}

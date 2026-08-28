// La evidencia y el informe: lo que se adjunta, lo que nunca, y lo que se lee.
//
// **Sin navegador.** Enmascarar una credencial, cortar cuarenta mil filas y
// armar un HTML son decisiones sobre datos y texto. Se prueban con una tabla, y
// así la frase que va a salir en un cierre de sprint está comprobada antes de
// que exista el reporte.
//
// Lo que más pruebas tiene es el enmascarado, y por una razón: **es lo único de
// aquí que, si falla, no se nota**. Un informe con una tabla mal alineada se ve;
// uno con el token de producción escrito dentro, no — hasta que lo lee alguien
// a quien se le mandó.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Evidence and the report: what gets attached, what never does, and what gets
// read.
//
// No browser. Masking a credential, cutting forty thousand rows and assembling
// HTML are decisions about data and text.
//
// Masking has the most tests, for one reason: it is the only thing here that
// does not show when it breaks. A report with a misaligned table is visible; one
// with the production token written inside is not — until it is read by whoever
// it was sent to.
#include <QtTest>

#include <QJsonDocument>
#include <QJsonObject>

#include "lemon/CasoDePrueba.h"
#include "lemon/Evidencia.h"
#include "lemon/Informe.h"
#include "prueba.h"

using namespace lemon;

class PruebaInforme : public QObject {
    Q_OBJECT

private:
    static QJsonArray filasDePrueba(int cuantas) {
        QJsonArray filas;
        for (int i = 0; i < cuantas; ++i) {
            QJsonObject fila;
            fila.insert(QStringLiteral("id"), QStringLiteral("A-%1").arg(i));
            fila.insert(QStringLiteral("estado"), QStringLiteral("P"));
            filas.append(fila);
        }
        return filas;
    }

private slots:
    // ── el enmascarado ────────────────────────────────────────────────────
    //
    // **Ni en la consulta, ni en el resultado, ni en una cabecera** (§6).
    void unaCredencialNoSaleEnLaConsulta() {
        Evidencias e;
        e.loQueNoPuedeSalir({QStringLiteral("s3cr3t0-de-produccion")});
        e.consulta(QStringLiteral("tms"),
                   QStringLiteral("SELECT * FROM sesiones WHERE token = 's3cr3t0-de-produccion'"),
                   {}, QJsonArray());

        const QString salio = e.todas().first().texto;
        QVERIFY(!salio.contains(QStringLiteral("s3cr3t0-de-produccion")));
        // Y sigue siendo legible: lo que se tapa es el valor, no la consulta.
        QVERIFY(salio.contains(QStringLiteral("SELECT")));
    }

    // Ni en el resultado. Una consulta que devuelve la columna `token` deja el
    // secreto en las filas aunque la consulta en sí no lo llevara, y tapar solo
    // la consulta sería tapar la mitad.
    void unaCredencialNoSaleEnLasFilas() {
        Evidencias e;
        e.loQueNoPuedeSalir({QStringLiteral("abcd-1234-token")});

        QJsonObject fila;
        fila.insert(QStringLiteral("usuario"), QStringLiteral("qa"));
        fila.insert(QStringLiteral("token"), QStringLiteral("abcd-1234-token"));
        QJsonArray filas;
        filas.append(fila);
        e.tabla(QStringLiteral("Sesiones"), {QStringLiteral("usuario"), QStringLiteral("token")},
                filas);

        const QString comoTexto = QString::fromUtf8(
            QJsonDocument(e.todas().first().filas).toJson(QJsonDocument::Compact));
        QVERIFY(!comoTexto.contains(QStringLiteral("abcd-1234-token")));
        QVERIFY(comoTexto.contains(QStringLiteral("qa")));
    }

    // Y una cabecera de autenticación se tapa **por su nombre**, aunque nadie
    // haya declarado su valor como secreto. Esperar a que alguien lo declare es
    // esperar a que alguien se acuerde.
    void unaCabeceraDeAutenticacionSeTapaPorSuNombre() {
        QVERIFY(esCabeceraDeAutenticacion(QStringLiteral("Authorization")));
        QVERIFY(esCabeceraDeAutenticacion(QStringLiteral("authorization")));
        QVERIFY(esCabeceraDeAutenticacion(QStringLiteral("Cookie")));
        QVERIFY(esCabeceraDeAutenticacion(QStringLiteral("X-Api-Key")));
        QVERIFY(!esCabeceraDeAutenticacion(QStringLiteral("Content-Type")));

        const QString tapada = enmascararCabecera(QStringLiteral("Authorization"),
                                                  QStringLiteral("Bearer eyJhbGciOi"), {});
        QVERIFY(!tapada.contains(QStringLiteral("eyJhbGciOi")));

        // Y una que no lo es, se deja: tapar de más deja el informe sin lo que
        // hacía falta para entenderlo.
        QCOMPARE(enmascararCabecera(QStringLiteral("Content-Type"),
                                    QStringLiteral("application/json"), {}),
                 QStringLiteral("application/json"));
    }

    // El tapado no conserva el largo. Uno que lo conservara diría cuántos
    // caracteres tenía la clave, que es la mitad de lo que hace falta para
    // adivinarla.
    void elTapadoNoDiceCuantoMedia() {
        const QString corta = enmascarar(QStringLiteral("clave"), {QStringLiteral("clave")});
        const QString larga = enmascarar(QStringLiteral("claveMuchoMasLargaQueLaOtra"),
                                         {QStringLiteral("claveMuchoMasLargaQueLaOtra")});
        QCOMPARE(corta, larga);
    }

    // ── el tope de filas ──────────────────────────────────────────────────
    //
    // Y lo que se quedó fuera **se dice**. Enseñar doscientas de cuarenta mil
    // como si fueran todas es peor que no enseñar ninguna.
    void unaConsultaEnormeSeCortaYSeDice() {
        Evidencias e;
        e.establecerTopeDeFilas(10);
        e.tabla(QStringLiteral("Peajes"), {}, filasDePrueba(1000));

        QCOMPARE(e.todas().first().filas.size(), 10);
        QCOMPARE(e.todas().first().filasQueSobraron, 990);
    }

    void loQueCabeNoSeCorta() {
        Evidencias e;
        e.establecerTopeDeFilas(10);
        e.tabla(QStringLiteral("Peajes"), {}, filasDePrueba(3));
        QCOMPARE(e.todas().first().filas.size(), 3);
        QCOMPARE(e.todas().first().filasQueSobraron, 0);
    }

    // ── el adjuntado automático viene apagado ─────────────────────────────
    //
    // Por ahí pasan datos de clientes, así que encenderlo es una decisión de
    // quien monta la suite y no algo que ocurra por descuido.
    void elAdjuntadoAutomaticoVieneApagado() {
        Evidencias e;
        QVERIFY(!e.seAdjuntanSolas());
        e.adjuntarLasConsultasSolas(true);
        QVERIFY(e.seAdjuntanSolas());
    }

    // ── la evidencia va en el paso, y en orden ────────────────────────────
    //
    // Una consulta antes de la acción y otra después cuentan una historia;
    // agrupadas por tipo no cuentan nada.
    void laEvidenciaVaEnOrdenDentroDelPaso() {
        CasoDePrueba caso;
        DatosDelCaso d;
        d.titulo = QStringLiteral("El peaje duplicado no se procesa dos veces");
        caso.declarar(d);

        Evidencias e;
        caso.abrirPaso(QStringLiteral("procesar"));
        e.tabla(QStringLiteral("Antes"), {}, filasDePrueba(1));
        e.nota(QStringLiteral("Se lanzó el proceso"));
        e.tabla(QStringLiteral("Después"), {}, filasDePrueba(1));
        caso.adjuntar(e.llevarselas());
        caso.cerrarPaso(10);

        const QList<UnaEvidencia>& puestas = caso.pasos().first().evidencias;
        QCOMPARE(puestas.size(), 3);
        QCOMPARE(puestas.at(0).titulo, QStringLiteral("Antes"));
        QCOMPARE(puestas.at(1).clase, ClaseDeEvidencia::Nota);
        QCOMPARE(puestas.at(2).titulo, QStringLiteral("Después"));
    }

    // Fuera de un paso se descarta. Guardarla suelta sería enseñarla en un
    // sitio del informe donde nadie sabría de qué habla.
    void laEvidenciaFueraDeUnPasoSeDescarta() {
        CasoDePrueba caso;
        UnaEvidencia suelta;
        suelta.titulo = QStringLiteral("perdida");
        caso.adjuntar(suelta);
        QVERIFY(caso.pasos().isEmpty());
    }

    // ── el informe ────────────────────────────────────────────────────────
    void elHtmlNoPideNadaPorLaRed() {
        LaEjecucion eje;
        eje.proyecto = QStringLiteral("Peajes");
        eje.navegador = QStringLiteral("Chromium 131");
        CasoDePrueba caso;
        DatosDelCaso d;
        d.titulo = QStringLiteral("Entrar");
        caso.declarar(d);
        caso.abrirPaso(QStringLiteral("uno"));
        caso.laAsercionEncontro(QStringLiteral("ok"));
        caso.cerrarPaso(5);
        eje.casos.append(caso);

        const QString html = Informe::comoHtml(eje);

        // Ni una hoja de estilo, ni una fuente, ni una imagen por dirección.
        // Un informe que pide algo por la red es un informe que un día se ve en
        // blanco, y esta es la prueba que lo impide.
        QVERIFY(!html.contains(QStringLiteral("http://")));
        QVERIFY(!html.contains(QStringLiteral("https://")));
        QVERIFY(!html.contains(QStringLiteral("<link")));
        QVERIFY(!html.contains(QStringLiteral("<script")));
        QVERIFY(html.contains(QStringLiteral("<style>")));
        QVERIFY(html.contains(QStringLiteral("Chromium 131")));
    }

    // Los que fallaron, arriba. Nadie abre esto para leer lo que salió bien.
    void losFallosVanArriba() {
        LaEjecucion eje;

        CasoDePrueba bien;
        DatosDelCaso db;
        db.titulo = QStringLiteral("El que pasa");
        bien.declarar(db);
        bien.abrirPaso(QStringLiteral("x"));
        bien.laAsercionEncontro(QStringLiteral("ok"));
        bien.cerrarPaso(1);

        CasoDePrueba mal;
        DatosDelCaso dm;
        dm.titulo = QStringLiteral("El que falla");
        mal.declarar(dm);
        mal.abrirPaso(QStringLiteral("x"));
        mal.fallo(QStringLiteral("no cuadró"));
        mal.cerrarPaso(1);

        eje.casos.append(bien);   // el bueno primero, a propósito
        eje.casos.append(mal);

        const QString html = Informe::comoHtml(eje);
        QVERIFY(html.indexOf(QStringLiteral("El que falla"))
                < html.indexOf(QStringLiteral("El que pasa")));
    }

    // Y los pasos no ejecutados **salen**. Un informe con siete pasos donde el
    // caso tenía diez miente por omisión, y es la mentira más fácil de cometer
    // sin querer: basta con recorrer solo lo que corrió.
    void losPasosNoEjecutadosSalenEnElInforme() {
        LaEjecucion eje;
        CasoDePrueba caso;
        DatosDelCaso d;
        d.titulo = QStringLiteral("Cinco pasos");
        caso.declarar(d);
        for (int i = 1; i <= 5; ++i) {
            const QString cual = QStringLiteral("paso %1").arg(i);
            if (caso.abrirPaso(cual)) {
                caso.laAsercionEncontro(QStringLiteral("ok"));
                if (i == 3) caso.fallo(QStringLiteral("no cuadró"));
                caso.cerrarPaso(1);
            }
        }
        eje.casos.append(caso);

        const QString html = Informe::comoHtml(eje);
        for (int i = 1; i <= 5; ++i)
            QVERIFY(html.contains(QStringLiteral("paso %1").arg(i)));
        QCOMPARE(Informe::cuantosPasos(eje, ComoAcabo::NoSeEjecuto), 2);
        QVERIFY(html.contains(QStringLiteral("sin-correr")));
    }

    // El JSON existe para que un servidor de integración lo consuma **sin
    // analizar HTML**. Analizar HTML para sacar un resultado es lo que obliga a
    // no cambiar nunca el diseño.
    void elJsonSeLeeSinAnalizarHtml() {
        LaEjecucion eje;
        eje.proyecto = QStringLiteral("Peajes");
        CasoDePrueba caso;
        DatosDelCaso d;
        d.id = QStringLiteral("TC-A07");
        d.titulo = QStringLiteral("Entrar");
        d.ticket = QStringLiteral("US759581");
        caso.declarar(d);
        caso.abrirPaso(QStringLiteral("uno"));
        caso.esperar(QStringLiteral("Sale el panel"));
        caso.laAsercionEncontro(QStringLiteral("Salió el panel"));
        caso.cerrarPaso(7);
        eje.casos.append(caso);

        const QJsonObject leido =
            QJsonDocument::fromJson(Informe::comoJson(eje).toUtf8()).object();

        QCOMPARE(leido.value(QStringLiteral("project")).toString(), QStringLiteral("Peajes"));
        const QJsonObject resumen = leido.value(QStringLiteral("summary")).toObject();
        QCOMPARE(resumen.value(QStringLiteral("cases_passed")).toInt(), 1);
        QCOMPARE(resumen.value(QStringLiteral("steps_passed")).toInt(), 1);

        const QJsonObject unCaso =
            leido.value(QStringLiteral("cases")).toArray().first().toObject();
        QCOMPARE(unCaso.value(QStringLiteral("id")).toString(), QStringLiteral("TC-A07"));
        QCOMPARE(unCaso.value(QStringLiteral("ticket")).toString(),
                 QStringLiteral("US759581"));

        const QJsonObject unPaso =
            unCaso.value(QStringLiteral("steps")).toArray().first().toObject();
        // El número lo pone el informe, no la macro.
        QCOMPARE(unPaso.value(QStringLiteral("n")).toInt(), 1);
        QCOMPARE(unPaso.value(QStringLiteral("outcome")).toString(),
                 QStringLiteral("passed"));
        QCOMPARE(unPaso.value(QStringLiteral("expected")).toString(),
                 QStringLiteral("Sale el panel"));
    }

    // Una captura va incrustada, no por dirección: una imagen por dirección se
    // pierde en cuanto el informe cambia de carpeta.
    void unaCapturaVaDentroDelArchivo() {
        LaEjecucion eje;
        CasoDePrueba caso;
        DatosDelCaso d;
        d.titulo = QStringLiteral("Con captura");
        caso.declarar(d);
        caso.abrirPaso(QStringLiteral("mirar"));
        Evidencias e;
        e.captura(QStringLiteral("Pantalla de confirmación"),
                  QByteArray("\x89PNG\r\n\x1a\n-fingida-", 20));
        caso.adjuntar(e.llevarselas());
        caso.laAsercionEncontro(QStringLiteral("ok"));
        caso.cerrarPaso(3);
        eje.casos.append(caso);

        const QString html = Informe::comoHtml(eje);
        QVERIFY(html.contains(QStringLiteral("data:image/png;base64,")));
        QVERIFY(html.contains(QStringLiteral("Pantalla de confirmación")));
    }

    // El color y el logo del cliente. Es lo que hace que el informe se firme
    // con orgullo en vez de reformatearlo a mano.
    void elColorYElLogoSonDelCliente() {
        LaEjecucion eje;
        eje.colorPrincipal = QStringLiteral("#0B5FFF");
        eje.logoPng = QStringLiteral("aGVjaG8=");
        eje.piePagina = QStringLiteral("Confidencial · Peajes S.A.");

        const QString html = Informe::comoHtml(eje);
        QVERIFY(html.contains(QStringLiteral("#0B5FFF")));
        QVERIFY(html.contains(QStringLiteral("aGVjaG8=")));
        QVERIFY(html.contains(QStringLiteral("Confidencial")));
    }

    // Y lo que venga de la aplicación no puede romper el HTML. Un título con un
    // `<script>` dentro sería una inyección en un documento que alguien abre.
    void loQueVieneDeLaAplicacionNoRompeElHtml() {
        LaEjecucion eje;
        CasoDePrueba caso;
        DatosDelCaso d;
        d.titulo = QStringLiteral("<script>alert(1)</script>");
        caso.declarar(d);
        caso.abrirPaso(QStringLiteral("uno"));
        caso.real(QStringLiteral("<img onerror=alert(1)>"));
        caso.cerrarPaso(1);
        eje.casos.append(caso);

        const QString html = Informe::comoHtml(eje);
        QVERIFY(!html.contains(QStringLiteral("<script>alert")));
        QVERIFY(!html.contains(QStringLiteral("<img onerror")));
        QVERIFY(html.contains(QStringLiteral("&lt;script&gt;")));
    }
};

LEMON_PRUEBA(PruebaInforme);

#include "tst_informe.moc"

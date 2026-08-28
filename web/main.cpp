// `lemon-web` — el proceso que maneja el navegador.
//
// Por ahora hace una sola cosa, y es la que acepta P.1 (`Docs/LemonPie.md`
// §11): **abre una página y la cierra**. Sirve para comprobar a mano que hay
// navegador, que arranca con perfil limpio y que contesta por CDP, sin tener
// que montar una macro encima.
//
//     lemon-web --abrir https://example.com --sitios example.com
//     lemon-web --pie caso.lua --informe salida.html
//     lemon-web --ayudante https://intranet --sitios intranet
//     lemon-web --cual                    solo dice qué navegador usaría
//     lemon-web --sin-ventana --abrir …   el modo que se enciende, no el normal
//
// Los verbos de `web.*` llegan en P.5 y entran por aquí, hablando por la
// entrada y la salida como hacen `lemon-http` y `lemon-sql`.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon-web` — the process that drives the browser.
//
// For now it does one thing, the one that accepts P.1: it opens a page and
// closes it. Enough to check by hand that there is a browser, that it starts
// with a clean profile and that it answers over CDP.
#include <QCoreApplication>
#include <QFile>
#include <QThread>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>

#include "CorredorDePie.h"
#include "GuionDeBusqueda.h"
#include "Pagina.h"
#include "Sugerencia.h"
#include "Navegador.h"
#include "lemon/Informe.h"
#include "lemon/Textos.h"

namespace {

int decir(const QString& que) {
    QTextStream(stdout) << que << Qt::endl;
    return 0;
}

int fallar(const QString& que) {
    QTextStream(stderr) << que << Qt::endl;
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments();

    QString aDonde;
    QString dichoAMano;
    QStringList sitios;
    QString elCaso;
    QString elAyudante;
    QString elInforme;
    QString proyecto;
    QString entorno;
    bool conVentana = true;
    bool soloDecirCual = false;

    for (int i = 1; i < args.size(); ++i) {
        const QString a = args.at(i);
        if (a == QLatin1String("--abrir") && i + 1 < args.size()) aDonde = args.at(++i);
        else if (a == QLatin1String("--navegador") && i + 1 < args.size()) dichoAMano = args.at(++i);
        else if (a == QLatin1String("--sin-ventana")) conVentana = false;
        else if (a == QLatin1String("--cual")) soloDecirCual = true;
        else if (a == QLatin1String("--pie") && i + 1 < args.size()) elCaso = args.at(++i);
        else if (a == QLatin1String("--ayudante") && i + 1 < args.size())
            elAyudante = args.at(++i);
        else if (a == QLatin1String("--informe") && i + 1 < args.size())
            elInforme = args.at(++i);
        else if (a == QLatin1String("--proyecto") && i + 1 < args.size())
            proyecto = args.at(++i);
        else if (a == QLatin1String("--entorno") && i + 1 < args.size())
            entorno = args.at(++i);
        else if (a == QLatin1String("--sitios") && i + 1 < args.size())
            sitios = args.at(++i).split(QLatin1Char(','), Qt::SkipEmptyParts);
    }

    // Sin arrancar nada: solo mirar qué habría. Es lo primero que se pregunta
    // cuando una suite no corre en el equipo de otro.
    if (soloDecirCual) {
        const lemon::ElNavegador cual =
            lemon::buscarElNavegador(QCoreApplication::applicationDirPath(), dichoAMano);
        if (!cual.vale()) return fallar(lemon::nombreDeDondeSalio(lemon::DeDondeSalio::NoHay));
        return decir(lemon::nombreDeDondeSalio(cual.deDonde) + QStringLiteral(" · ") + cual.ruta);
    }

    QString porque;

    // ── el ayudante de selectores (P.9) ─────────────────────────────────────
    //
    // Alguien que no escribe Lua senala un boton y se lleva el paso pegado. Es
    // la forma barata de traer al QA manual sin el problema de la grabacion:
    // aqui no se genera codigo que nadie mantiene, se propone **un** selector y
    // se dice por que ese.
    if (!elAyudante.isEmpty()) {
        lemon::Navegador ayudante;
        // Con ventana **siempre**: es lo unico que tiene sentido. Alguien tiene
        // que ver la pagina para poder senalar en ella.
        ayudante.establecerConVentana(true);
        ayudante.establecerEsperaDeArranque(30000);
        ayudante.declararLosSitios(sitios);
        if (!ayudante.abrir(&porque)) return fallar(porque);

        lemon::Pestana suya;
        if (!ayudante.abrirPestana(elAyudante, &suya, &porque)) return fallar(porque);

        lemon::Pagina pagina(&ayudante, suya);
        pagina.preparar(&porque);
        QJsonValue nada;
        pagina.evaluar(QString::fromUtf8(lemon::guionDelAyudante()), &nada, nullptr);

        decir(lemon::T(lemon::Txt::sugiere_senalaAlgo));

        // Se pregunta a la pagina cada poco. El clic ya esta atendido dentro
        // —se para ahi mismo, para que la pagina no navegue y se lleve por
        // delante lo que acaban de senalar— y aqui solo se recoge.
        while (ayudante.estaAbierto()) {
            QJsonValue leido;
            if (!pagina.evaluar(
                    QStringLiteral("window.__lemonAyudante && window.__lemonAyudante.recoger()"),
                    &leido, nullptr))
                break;

            const QJsonObject ficha = leido.toObject();
            if (!ficha.isEmpty()) {
                lemon::FichaDelElemento f;
                f.etiqueta = ficha.value(QStringLiteral("tag")).toString();
                f.atributoDePrueba = ficha.value(QStringLiteral("testid")).toString();
                f.id = ficha.value(QStringLiteral("id")).toString();
                f.nombre = ficha.value(QStringLiteral("name")).toString();
                f.ariaLabel = ficha.value(QStringLiteral("aria")).toString();
                f.papel = ficha.value(QStringLiteral("role")).toString();
                f.texto = ficha.value(QStringLiteral("text")).toString();
                f.laEtiquetaQueLoNombra = ficha.value(QStringLiteral("label")).toString();
                for (const QJsonValue& c : ficha.value(QStringLiteral("classes")).toArray())
                    f.clases << c.toString();
                f.cuantosConEseTexto = ficha.value(QStringLiteral("sameText")).toInt(1);
                f.cuantosConEsaClase = ficha.value(QStringLiteral("sameClass")).toInt(1);

                const QString propuesto =
                    lemon::sugerirSelector(f, QStringLiteral("data-testid"));
                const QString razon = lemon::porQueEse(f, QStringLiteral("data-testid"));

                if (propuesto.isEmpty()) {
                    decir(razon);
                } else {
                    // Pegado y listo para poner en un caso, con el porque
                    // debajo: quien empieza aprende el criterio en vez de
                    // copiar sin saber.
                    decir(QStringLiteral("web.click(\"%1\")").arg(propuesto));
                    decir(QStringLiteral("  -- ") + razon);
                }
            }
            QThread::msleep(200);
        }
        return 0;
    }

    // ── lemon pie: correr un caso y sacar su informe ────────────────────────
    //
    // Es P.8. Y el codigo de salida importa mas de lo que parece: lo unico que
    // lee un agente de integracion continua es eso. Cero si todo paso, uno si
    // algo fallo, **dos si ni siquiera se pudo correr** — que es distinto, y
    // quien lo recibe tiene que poder distinguirlo.
    if (!elCaso.isEmpty()) {
        lemon::CorredorDePie corredor;
        lemon::CorredorDePie::ComoCorrer como;
        como.conVentana = conVentana;
        como.proyecto = proyecto;
        como.entorno = entorno;
        corredor.establecerComoCorrer(como);

        if (!corredor.correr(elCaso, &porque)) {
            fallar(porque);
            return 2;
        }

        if (!elInforme.isEmpty()) {
            const bool esJson = elInforme.endsWith(QLatin1String(".json"),
                                                   Qt::CaseInsensitive);
            QFile salida(elInforme);
            if (!salida.open(QIODevice::WriteOnly | QIODevice::Truncate))
                return fallar(elInforme);
            salida.write((esJson ? lemon::Informe::comoJson(corredor.ejecucion())
                                 : lemon::Informe::comoHtml(corredor.ejecucion()))
                             .toUtf8());
            salida.close();
            decir(elInforme);
        }

        const lemon::LaEjecucion& eje = corredor.ejecucion();
        decir(lemon::F(lemon::Txt::pie_resumen)
                  .con(QStringLiteral("pasaron"), lemon::Informe::cuantosCasos(eje, true))
                  .con(QStringLiteral("fallaron"), lemon::Informe::cuantosCasos(eje, false))
                  .con(QStringLiteral("bien"),
                       lemon::Informe::cuantosPasos(eje, lemon::ComoAcabo::Bien))
                  .con(QStringLiteral("mal"),
                       lemon::Informe::cuantosPasos(eje, lemon::ComoAcabo::Mal))
                  .con(QStringLiteral("sinCorrer"),
                       lemon::Informe::cuantosPasos(eje, lemon::ComoAcabo::NoSeEjecuto)));
        return corredor.codigoDeSalida();
    }

    lemon::Navegador navegador;
    navegador.establecerNavegadorDichoAMano(dichoAMano);
    navegador.establecerConVentana(conVentana);
    // Sin esto no sale ni una peticion, y esa es la idea: la guardia empieza
    // cerrada. `--sitios` es lo que en una macro seria `browser(a.com, b.com)`.
    navegador.declararLosSitios(sitios);

    if (!navegador.abrir(&porque)) return fallar(porque);

    decir(lemon::nombreDeDondeSalio(navegador.cual().deDonde) + QStringLiteral(" · ")
          + navegador.version());

    if (!aDonde.isEmpty()) {
        lemon::Pestana pestana;
        if (!navegador.abrirPestana(aDonde, &pestana, &porque)) {
            // La guardia parando una navegacion no es un fallo del programa: es
            // el programa haciendo su trabajo. Se dice y se sale con 1, que es
            // lo que un agente de integracion sabe leer.
            fallar(porque);
            decir(lemon::F(lemon::Txt::guardia_resumen)
                      .con(QStringLiteral("dejadas"), navegador.guardia().cuantasDejo())
                      .con(QStringLiteral("paradas"), navegador.guardia().cuantasParo()));
            return 1;
        }
        decir(aDonde + QStringLiteral(" · ") + pestana.id);

        // Y se le da tiempo a cargar lo que la pagina pida por dentro. Sin
        // esto el proceso se cierra antes, y «no paro ninguna» se lee igual que
        // «no miro ninguna».
        navegador.atenderUnRato(2000);
        navegador.cerrarPestana(pestana, nullptr);
    }

    // Y se cierra. El destructor lo haría igual: está escrito aquí para que se
    // vea que la promesa de no dejar un Chromium huérfano no depende de nada.
    decir(lemon::F(lemon::Txt::guardia_resumen)
              .con(QStringLiteral("dejadas"), navegador.guardia().cuantasDejo())
              .con(QStringLiteral("paradas"), navegador.guardia().cuantasParo()));
    if (navegador.guardia().cuantasParo() > 0) {
        decir(lemon::F(lemon::Txt::guardia_cuantasParo, navegador.guardia().cuantasParo())
                  .con(QStringLiteral("n"), navegador.guardia().cuantasParo())
              + QStringLiteral(" ")
              + navegador.guardia().loQueParo().join(QStringLiteral(", ")));
    }

    navegador.cerrar();
    return 0;
}

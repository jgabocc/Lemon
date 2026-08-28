#include "lemon/Informe.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "lemon/Textos.h"

namespace lemon {

namespace {

QString escapar(const QString& s) {
    QString fuera = s;
    fuera.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    fuera.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    fuera.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    fuera.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return fuera;
}

const char* claseDe(ComoAcabo cual) {
    switch (cual) {
        case ComoAcabo::Bien: return "bien";
        case ComoAcabo::Mal: return "mal";
        case ComoAcabo::Preparacion: return "prep";
        case ComoAcabo::NoSeEjecuto: return "sin-correr";
    }
    return "prep";
}

const char* claveDe(ComoAcabo cual) {
    switch (cual) {
        case ComoAcabo::Bien: return "passed";
        case ComoAcabo::Mal: return "failed";
        case ComoAcabo::Preparacion: return "setup";
        case ComoAcabo::NoSeEjecuto: return "not_run";
    }
    return "setup";
}

// Una tabla de filas, con sus columnas. Si no se declararon columnas, se sacan
// del primer objeto: una consulta que las trae no tiene por que repetirlas.
QString comoTabla(const UnaEvidencia& una) {
    QStringList columnas = una.columnas;
    if (columnas.isEmpty() && !una.filas.isEmpty() && una.filas.first().isObject())
        columnas = una.filas.first().toObject().keys();

    QString html = QStringLiteral("<table class=\"filas\"><thead><tr>");
    for (const QString& c : columnas) html += QStringLiteral("<th>%1</th>").arg(escapar(c));
    html += QStringLiteral("</tr></thead><tbody>");

    for (const QJsonValue& v : una.filas) {
        html += QStringLiteral("<tr>");
        const QJsonObject fila = v.toObject();
        for (const QString& c : columnas) {
            const QJsonValue celda = fila.value(c);
            const QString texto = celda.isString() ? celda.toString()
                                  : celda.isNull() ? QString()
                                                   : QString::fromUtf8(QJsonDocument::fromVariant(
                                                                           celda.toVariant())
                                                                           .toJson(QJsonDocument::Compact))
                                                         .trimmed();
            html += QStringLiteral("<td>%1</td>").arg(escapar(texto));
        }
        html += QStringLiteral("</tr>");
    }
    html += QStringLiteral("</tbody></table>");

    // Y lo que se quedo fuera **se dice**. Ensenar doscientas filas de cuarenta
    // mil como si fueran todas es peor que no ensenar ninguna.
    if (una.filasQueSobraron > 0) {
        html += QStringLiteral("<p class=\"recortada\">%1</p>")
                    .arg(escapar(F(Txt::informe_filasFuera, una.filasQueSobraron)
                                     .con(QStringLiteral("n"), una.filasQueSobraron)));
    }
    return html;
}

QString comoHtmlUnaEvidencia(const UnaEvidencia& una) {
    QString html = QStringLiteral("<div class=\"evidencia\">");
    if (!una.titulo.isEmpty())
        html += QStringLiteral("<h4>%1</h4>").arg(escapar(una.titulo));

    switch (una.clase) {
        case ClaseDeEvidencia::Nota:
            html += QStringLiteral("<p class=\"nota\">%1</p>").arg(escapar(una.texto));
            break;
        case ClaseDeEvidencia::Consulta:
            // La consulta **y** su resultado. Ensenar solo el resultado deja a
            // quien lo lee sin saber que se pregunto.
            html += QStringLiteral("<pre class=\"sql\">%1</pre>").arg(escapar(una.texto));
            html += comoTabla(una);
            break;
        case ClaseDeEvidencia::Tabla:
            html += comoTabla(una);
            break;
        case ClaseDeEvidencia::Json:
        case ClaseDeEvidencia::Peticion:
            html += QStringLiteral("<pre>%1</pre>").arg(escapar(una.texto));
            break;
        case ClaseDeEvidencia::Captura:
            // Incrustada. Una imagen por direccion es una imagen que se pierde
            // en cuanto el informe cambia de carpeta.
            html += QStringLiteral("<img alt=\"%1\" src=\"data:image/png;base64,%2\">")
                        .arg(escapar(una.titulo),
                             QString::fromLatin1(una.datos.toBase64()));
            break;
        case ClaseDeEvidencia::Archivo:
            html += QStringLiteral("<p class=\"archivo\">%1</p>")
                        .arg(escapar(una.comoSeLlama));
            break;
    }
    return html + QStringLiteral("</div>");
}

QString comoHtmlUnPaso(const PasoDelCaso& paso, int numero) {
    QString html = QStringLiteral("<li class=\"paso %1\">").arg(QLatin1String(claseDe(paso.comoAcabo)));
    // El numero lo pone el informe, no la macro (§4): renumerar a mano al meter
    // un paso en medio es el trabajo tonto que toda herramienta acaba quitando.
    html += QStringLiteral("<div class=\"cabeza\"><span class=\"n\">%1</span>"
                           "<span class=\"que\">%2</span>"
                           "<span class=\"estado\">%3</span>"
                           "<span class=\"ms\">%4 ms</span></div>")
                .arg(numero)
                .arg(escapar(paso.descripcion),
                     escapar(nombreDeComoAcabo(paso.comoAcabo)))
                .arg(paso.ms);

    if (!paso.esperado.isEmpty())
        html += QStringLiteral("<p class=\"esperado\"><b>%1</b> %2</p>")
                    .arg(escapar(T(Txt::informe_esperado)), escapar(paso.esperado));
    if (!paso.reales.isEmpty())
        html += QStringLiteral("<p class=\"real\"><b>%1</b> %2</p>")
                    .arg(escapar(T(Txt::informe_real)),
                         escapar(paso.reales.join(QStringLiteral(" · "))));
    if (!paso.porque.isEmpty())
        html += QStringLiteral("<p class=\"porque\">%1</p>").arg(escapar(paso.porque));
    for (const QString& aviso : paso.avisos)
        html += QStringLiteral("<p class=\"aviso\">%1</p>").arg(escapar(aviso));

    for (const UnaEvidencia& una : paso.evidencias) html += comoHtmlUnaEvidencia(una);
    return html + QStringLiteral("</li>");
}

QString comoHtmlUnCaso(const CasoDePrueba& caso) {
    const bool paso = caso.paso();
    // Abierto si fallo. Nadie abre esto para leer lo que salio bien, asi que lo
    // que fallo se ve sin tener que desplegar nada.
    QString html = QStringLiteral("<details class=\"caso %1\"%2>")
                       .arg(QLatin1String(paso ? "bien" : "mal"),
                            paso ? QString() : QStringLiteral(" open"));

    const DatosDelCaso& d = caso.datos();
    html += QStringLiteral("<summary><span class=\"id\">%1</span>"
                           "<span class=\"titulo\">%2</span>"
                           "<span class=\"estado\">%3</span></summary>")
                .arg(escapar(d.id), escapar(d.titulo),
                     escapar(paso ? T(Txt::caso_paso) : T(Txt::caso_fallo)));

    html += QStringLiteral("<p class=\"meta\">");
    if (!d.modulo.isEmpty())
        html += QStringLiteral("<span>%1</span>").arg(escapar(d.modulo));
    if (!d.ticket.isEmpty())
        html += QStringLiteral("<span>%1</span>").arg(escapar(d.ticket));
    html += QStringLiteral("<span>%1 ms</span></p>").arg(caso.ms());

    html += QStringLiteral("<ol class=\"pasos\">");
    int n = 0;
    for (const PasoDelCaso& p : caso.pasos()) html += comoHtmlUnPaso(p, ++n);
    html += QStringLiteral("</ol></details>");
    return html;
}

// El estilo, entero y dentro. Sin fuentes de fuera y sin hojas por direccion:
// un informe que pide algo por la red es un informe que un dia se ve en blanco.
QString elEstilo(const QString& color) {
    const QString tinte = color.isEmpty() ? QStringLiteral("#7A1B2E") : color;
    return QStringLiteral(R"(<style>
:root{--tinte:%1;--bien:#1f7a4d;--mal:#b3261e;--prep:#6b6b6b;--sin:#9a9a9a;
--tinta:#1a1a1a;--suave:#5c5c5c;--linea:#e3e0dd;--fondo:#fbfaf9;--papel:#fff}
*{box-sizing:border-box}
body{margin:0;background:var(--fondo);color:var(--tinta);
font:15px/1.55 -apple-system,Segoe UI,Roboto,Helvetica,Arial,sans-serif}
.hoja{max-width:1040px;margin:0 auto;padding:32px 24px 64px}
header.eje{border-bottom:3px solid var(--tinte);padding-bottom:16px;margin-bottom:24px;
display:flex;gap:20px;align-items:flex-start;flex-wrap:wrap}
header.eje img{max-height:52px}
h1{margin:0 0 4px;font-size:24px;letter-spacing:-.01em}
.datos{display:flex;flex-wrap:wrap;gap:6px 20px;color:var(--suave);font-size:13px}
.datos b{color:var(--tinta);font-weight:600}
.resumen{display:flex;gap:10px;flex-wrap:wrap;margin:0 0 28px}
.cifra{background:var(--papel);border:1px solid var(--linea);border-radius:10px;
padding:10px 16px;min-width:104px}
.cifra .n{display:block;font-size:26px;font-weight:700;line-height:1.1;
font-variant-numeric:tabular-nums}
.cifra .q{font-size:12px;color:var(--suave);text-transform:uppercase;letter-spacing:.05em}
.cifra.mal .n{color:var(--mal)} .cifra.bien .n{color:var(--bien)}
details.caso{background:var(--papel);border:1px solid var(--linea);border-radius:10px;
margin:0 0 12px;overflow:hidden}
details.caso.mal{border-color:#e8b4b0}
summary{cursor:pointer;padding:12px 16px;display:flex;gap:12px;align-items:baseline;
font-weight:600}
summary .id{color:var(--suave);font-family:ui-monospace,Consolas,monospace;font-size:13px}
summary .titulo{flex:1}
summary .estado{font-size:12px;text-transform:uppercase;letter-spacing:.05em}
details.caso.mal summary .estado{color:var(--mal)}
details.caso.bien summary .estado{color:var(--bien)}
.meta{display:flex;gap:16px;margin:0;padding:0 16px 8px;color:var(--suave);font-size:12px}
ol.pasos{list-style:none;margin:0;padding:0 16px 16px}
li.paso{border-left:3px solid var(--prep);padding:8px 0 8px 14px;margin:0 0 10px}
li.paso.bien{border-color:var(--bien)} li.paso.mal{border-color:var(--mal)}
li.paso.sin-correr{border-color:var(--sin);opacity:.65}
.cabeza{display:flex;gap:10px;align-items:baseline}
.cabeza .n{color:var(--suave);font-variant-numeric:tabular-nums;min-width:22px}
.cabeza .que{flex:1;font-weight:600}
.cabeza .estado{font-size:12px;text-transform:uppercase;letter-spacing:.04em;color:var(--suave)}
.cabeza .ms{color:var(--suave);font-size:12px;font-variant-numeric:tabular-nums}
p.esperado,p.real{margin:4px 0 0;font-size:14px}
p.esperado b,p.real b{color:var(--suave);font-weight:600}
p.porque{margin:6px 0 0;color:var(--mal);font-size:14px}
p.aviso{margin:6px 0 0;color:#8a6d00;font-size:13px}
.evidencia{margin:10px 0 0;padding:10px 12px;background:var(--fondo);
border:1px solid var(--linea);border-radius:8px}
.evidencia h4{margin:0 0 6px;font-size:12px;text-transform:uppercase;
letter-spacing:.05em;color:var(--suave)}
.evidencia pre{margin:0;overflow-x:auto;font:12.5px/1.5 ui-monospace,Consolas,monospace;
white-space:pre-wrap;word-break:break-word}
.evidencia img{max-width:100%%;border:1px solid var(--linea);border-radius:6px;display:block}
table.filas{border-collapse:collapse;width:100%%;font-size:13px;display:block;overflow-x:auto}
table.filas th,table.filas td{border:1px solid var(--linea);padding:4px 8px;text-align:left;
white-space:nowrap}
table.filas th{background:#f1efed;font-weight:600}
p.recortada{margin:6px 0 0;color:var(--suave);font-size:12px;font-style:italic}
footer{margin-top:40px;padding-top:14px;border-top:1px solid var(--linea);
color:var(--suave);font-size:12px;display:flex;justify-content:space-between;gap:16px}
@media print{
  body{background:#fff}
  details.caso{break-inside:avoid;page-break-after:always;border:none}
  details.caso:last-child{page-break-after:auto}
  summary{list-style:none}
}
@media (prefers-color-scheme:dark){
  :root{--tinta:#ececec;--suave:#a5a5a5;--linea:#333;--fondo:#141414;--papel:#1c1c1c;
  --tinte:%1;--bien:#4ec48b;--mal:#ff8a80}
  table.filas th{background:#242424}
}
</style>)")
        .arg(escapar(tinte));
}

}  // namespace

int Informe::cuantosCasos(const LaEjecucion& que, bool pasaron) {
    int n = 0;
    for (const CasoDePrueba& c : que.casos)
        if (c.paso() == pasaron) ++n;
    return n;
}

int Informe::cuantosPasos(const LaEjecucion& que, ComoAcabo cual) {
    int n = 0;
    for (const CasoDePrueba& c : que.casos) n += c.cuantos(cual);
    return n;
}

QString Informe::comoHtml(const LaEjecucion& que) {
    // Los fallos arriba (§7). Nadie abre esto para leer lo que salio bien, y
    // ordenarlo al final es lo que evita tener que buscar el rojo entre
    // cuarenta verdes.
    QList<const CasoDePrueba*> ordenados;
    for (const CasoDePrueba& c : que.casos)
        if (!c.paso()) ordenados.append(&c);
    for (const CasoDePrueba& c : que.casos)
        if (c.paso()) ordenados.append(&c);

    const int fallaron = cuantosCasos(que, false);
    const int pasaron = cuantosCasos(que, true);

    QString html = QStringLiteral("<!doctype html>\n<html lang=\"es\"><head>"
                                  "<meta charset=\"utf-8\">"
                                  "<meta name=\"viewport\" content=\"width=device-width,"
                                  "initial-scale=1\"><title>%1</title>")
                       .arg(escapar(que.proyecto.isEmpty() ? T(Txt::informe_titulo)
                                                           : que.proyecto));
    html += elEstilo(que.colorPrincipal);
    html += QStringLiteral("</head><body><div class=\"hoja\">");

    html += QStringLiteral("<header class=\"eje\">");
    if (!que.logoPng.isEmpty())
        html += QStringLiteral("<img alt=\"\" src=\"data:image/png;base64,%1\">")
                    .arg(que.logoPng);
    html += QStringLiteral("<div><h1>%1</h1><div class=\"datos\">")
                .arg(escapar(que.proyecto.isEmpty() ? T(Txt::informe_titulo) : que.proyecto));

    struct Dato { const QString etiqueta; const QString valor; };
    const QList<Dato> datos = {
        {T(Txt::informe_cuando), que.cuando},
        {T(Txt::informe_maquina), que.maquina},
        {T(Txt::informe_usuario), que.usuario},
        {T(Txt::informe_entorno), que.entorno},
        {T(Txt::informe_navegador), que.navegador},
    };
    for (const Dato& d : datos) {
        if (d.valor.isEmpty()) continue;
        html += QStringLiteral("<span><b>%1</b> %2</span>")
                    .arg(escapar(d.etiqueta), escapar(d.valor));
    }
    html += QStringLiteral("<span><b>%1</b> %2 ms</span>")
                .arg(escapar(T(Txt::informe_duracion)))
                .arg(que.ms);
    html += QStringLiteral("</div></div></header>");

    html += QStringLiteral("<div class=\"resumen\">");
    struct Cifra { const char* clase; int n; QString que; };
    const QList<Cifra> cifras = {
        {"mal", fallaron, T(Txt::informe_casosFallaron)},
        {"bien", pasaron, T(Txt::informe_casosPasaron)},
        {"", cuantosPasos(que, ComoAcabo::Bien), T(Txt::informe_pasosBien)},
        {"", cuantosPasos(que, ComoAcabo::Mal), T(Txt::informe_pasosMal)},
        {"", cuantosPasos(que, ComoAcabo::Preparacion), T(Txt::informe_pasosPrep)},
        // Los que no se ejecutaron **salen siempre**, aunque sean cero. Un
        // informe que los esconde cuando los hay miente por omision.
        {"", cuantosPasos(que, ComoAcabo::NoSeEjecuto), T(Txt::informe_pasosSinCorrer)},
    };
    for (const Cifra& c : cifras) {
        html += QStringLiteral("<div class=\"cifra %1\"><span class=\"n\">%2</span>"
                               "<span class=\"q\">%3</span></div>")
                    .arg(QString::fromLatin1(c.clase))
                    .arg(c.n)
                    .arg(escapar(c.que));
    }
    html += QStringLiteral("</div>");

    for (const CasoDePrueba* c : ordenados) html += comoHtmlUnCaso(*c);

    html += QStringLiteral("<footer><span>%1</span><span>%2</span></footer>")
                .arg(escapar(que.piePagina), escapar(que.cuando));
    html += QStringLiteral("</div></body></html>\n");
    return html;
}

QString Informe::comoJson(const LaEjecucion& que) {
    QJsonArray casos;
    for (const CasoDePrueba& c : que.casos) {
        QJsonObject uno;
        uno.insert(QStringLiteral("id"), c.datos().id);
        uno.insert(QStringLiteral("title"), c.datos().titulo);
        uno.insert(QStringLiteral("module"), c.datos().modulo);
        uno.insert(QStringLiteral("ticket"), c.datos().ticket);
        uno.insert(QStringLiteral("passed"), c.paso());
        uno.insert(QStringLiteral("ms"), c.ms());

        QJsonArray pasos;
        int n = 0;
        for (const PasoDelCaso& p : c.pasos()) {
            QJsonObject uno2;
            uno2.insert(QStringLiteral("n"), ++n);
            uno2.insert(QStringLiteral("description"), p.descripcion);
            uno2.insert(QStringLiteral("expected"), p.esperado);
            uno2.insert(QStringLiteral("actual"), p.reales.join(QStringLiteral(" · ")));
            uno2.insert(QStringLiteral("outcome"), QString::fromLatin1(claveDe(p.comoAcabo)));
            uno2.insert(QStringLiteral("soft"), p.blando);
            uno2.insert(QStringLiteral("ms"), p.ms);
            if (!p.porque.isEmpty()) uno2.insert(QStringLiteral("reason"), p.porque);

            // La evidencia va **descrita, no incrustada**: quien consume el
            // JSON quiere saber que habia, no cargar tres megas de imagen en
            // una tuberia de integracion.
            QJsonArray evidencias;
            for (const UnaEvidencia& e : p.evidencias) {
                QJsonObject una;
                una.insert(QStringLiteral("title"), e.titulo);
                una.insert(QStringLiteral("rows"), e.filas.size());
                una.insert(QStringLiteral("rows_dropped"), e.filasQueSobraron);
                if (!e.texto.isEmpty()) una.insert(QStringLiteral("text"), e.texto);
                evidencias.append(una);
            }
            uno2.insert(QStringLiteral("evidence"), evidencias);
            pasos.append(uno2);
        }
        uno.insert(QStringLiteral("steps"), pasos);
        casos.append(uno);
    }

    QJsonObject resumen;
    resumen.insert(QStringLiteral("cases_passed"), cuantosCasos(que, true));
    resumen.insert(QStringLiteral("cases_failed"), cuantosCasos(que, false));
    resumen.insert(QStringLiteral("steps_passed"), cuantosPasos(que, ComoAcabo::Bien));
    resumen.insert(QStringLiteral("steps_failed"), cuantosPasos(que, ComoAcabo::Mal));
    resumen.insert(QStringLiteral("steps_setup"),
                   cuantosPasos(que, ComoAcabo::Preparacion));
    resumen.insert(QStringLiteral("steps_not_run"),
                   cuantosPasos(que, ComoAcabo::NoSeEjecuto));

    QJsonObject raiz;
    raiz.insert(QStringLiteral("project"), que.proyecto);
    raiz.insert(QStringLiteral("when"), que.cuando);
    raiz.insert(QStringLiteral("machine"), que.maquina);
    raiz.insert(QStringLiteral("user"), que.usuario);
    raiz.insert(QStringLiteral("environment"), que.entorno);
    raiz.insert(QStringLiteral("browser"), que.navegador);
    raiz.insert(QStringLiteral("ms"), que.ms);
    raiz.insert(QStringLiteral("summary"), resumen);
    raiz.insert(QStringLiteral("cases"), casos);

    return QString::fromUtf8(QJsonDocument(raiz).toJson(QJsonDocument::Indented));
}

}  // namespace lemon

#include "OrdenesDelBanco.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QSysInfo>

#include "Banco.h"
#include "ReporteDelBanco.h"
#include "lemon/Textos.h"

namespace lemon {

Respuesta OrdenesDelBanco::atender(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);
    const QString unoMas = orden.argumentos.value(1);
    const QString yOtro = orden.argumentos.value(2);

    // ── qué motores hay ─────────────────────────────────────────────────
    if (que == QLatin1String("list")) {
        const QStringList cuales = Banco::modulos();
        QJsonArray lista;
        for (const QString& c : cuales) lista.append(c);
        return Respuesta::ok(cuales.join(QLatin1Char('\n')), lista);
    }

    // ── correr ──────────────────────────────────────────────────────────
    if (que == QLatin1String("run")) {
        if (!unoMas.isEmpty() && !Banco::modulos().contains(unoMas))
            return Respuesta::error(
                F(Txt::banco_noHayEseModulo).con(QStringLiteral("cual"), unoMas),
                salida::noEsta);

        Vuelta v = Banco::correr(unoMas);
        v.cuando = QDateTime::currentDateTime().toString(
            QStringLiteral("yyyy-MM-dd-HHmmss"));
        v.equipo = QSysInfo::machineHostName();
        v.version = QStringLiteral(LEMON_VERSION);
        // **Qué se reinició entre módulos**, dicho en el informe. Con la lección
        // de T1 delante: el reset existía y no bastaba.
        v.loQueSeReinicia = {T(Txt::banco_seReinicia)};

        QString noSePudo;
        const QString donde = ReporteDelBanco::guardar(v, &noSePudo);

        // Lo anterior, para poder comparar en el acto.
        Vuelta antes;
        for (const QString& una : ReporteDelBanco::vueltas()) {
            if (una == v.cuando) continue;
            antes = ReporteDelBanco::leer(una);
            break;
        }

        QString texto = ReporteDelBanco::comoTexto(v, antes);
        if (v.comoEstaba.cargado())
            texto = F(Txt::banco_equipoCargado)
                        .con(QStringLiteral("cuanto"),
                             QString::number(v.comoEstaba.cpuDeFondo * 100.0, 'f', 0))
                    + QLatin1Char('\n') + texto;
        if (!donde.isEmpty())
            texto += QLatin1Char('\n')
                     + F(Txt::banco_informeEn).con(QStringLiteral("donde"), donde);

        QJsonObject datos = v.aJson();
        datos.insert(QStringLiteral("report"), donde);
        return Respuesta::ok(texto, datos);
    }

    // ── comparar dos ────────────────────────────────────────────────────
    if (que == QLatin1String("compare")) {
        const QStringList todas = ReporteDelBanco::vueltas();
        if (todas.size() < 2 && (unoMas.isEmpty() || yOtro.isEmpty()))
            return Respuesta::error(T(Txt::banco_noHayDosVueltas), salida::noEsta);

        // Sin nombres, las dos últimas: es lo que quiere quien acaba de correr.
        const QString cualA = unoMas.isEmpty() ? todas.value(0) : unoMas;
        const QString cualB = yOtro.isEmpty() ? todas.value(1) : yOtro;

        const Vuelta a = ReporteDelBanco::leer(cualA);
        const Vuelta b = ReporteDelBanco::leer(cualB);
        if (a.mediciones.isEmpty())
            return Respuesta::error(
                F(Txt::banco_noHayEsaVuelta).con(QStringLiteral("cual"), cualA),
                salida::noEsta);
        if (b.mediciones.isEmpty())
            return Respuesta::error(
                F(Txt::banco_noHayEsaVuelta).con(QStringLiteral("cual"), cualB),
                salida::noEsta);

        QJsonObject datos;
        datos.insert(QStringLiteral("a"), cualA);
        datos.insert(QStringLiteral("b"), cualB);
        datos.insert(QStringLiteral("run"), a.aJson());
        datos.insert(QStringLiteral("against"), b.aJson());
        return Respuesta::ok(ReporteDelBanco::comoTexto(a, b), datos);
    }

    return Respuesta::error(T(Txt::banco_usaLaConsola), salida::malEscrito);
}

}  // namespace lemon

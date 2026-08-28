#include "OrdenesDeApi.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QUrl>

#include "SalidaALaRed.h"
#include "lemon/Credenciales.h"
#include "lemon/PeticionesGuardadas.h"
#include "lemon/Peticiones.h"
#include "lemon/RegistroDeAcciones.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

QJsonObject comoJson(const Peticion_API& p) {
    QJsonObject o;
    o.insert(QStringLiteral("name"), p.nombre);
    o.insert(QStringLiteral("verb"), p.verbo);
    o.insert(QStringLiteral("url"), p.direccion);
    o.insert(QStringLiteral("environment"), p.entorno);
    // **Los nombres, jamás los valores.** Esto sale por `--json` y acaba en el
    // registro de un agente de integración continua.
    o.insert(QStringLiteral("credential"), p.credencial);
    o.insert(QStringLiteral("jwt"), p.jwt);
    o.insert(QStringLiteral("asks"), p.esDeLasQuePreguntan());
    o.insert(QStringLiteral("file"), p.ruta);
    return o;
}

// De dónde sale la petición: de lo guardado, o de un archivo `.lemonapi`.
//
// Los dos caminos valen y ninguno es obligatorio. Se mira primero lo guardado
// porque es lo que alguien acaba de escribir en la ventana.
Peticion_API buscarLa(const QString& cualQuiere, QString* porque) {
    const Peticion_API guardada = PeticionesGuardadas::porNombre(cualQuiere);
    if (guardada.vale()) return guardada;

    if (QFileInfo::exists(cualQuiere))
        return Peticiones::leerArchivo(cualQuiere, porque);

    if (porque)
        *porque = F(Txt::api_noHayEsa).con(QStringLiteral("cual"), cualQuiere);
    return {};
}

}  // namespace

int OrdenesDeApi::codigoSegunElEstado(int http) {
    if (http >= 200 && http < 400) return salida::bien;
    // Un 404 no es «no se entendió lo que se pidió» ni «no se pudo hablar con
    // Lemon»: es que el servidor contestó eso. Se distingue de lo demás con un
    // código propio para que un script pueda separarlo.
    if (http == 404) return salida::noEsta;
    return salida::fallo;
}

Respuesta OrdenesDeApi::atender(
    const Peticion& orden, const std::function<bool()>& hayQueCortar,
    const std::function<bool(const QString&)>& confirmar,
    const std::function<bool(const QString&)>& puedeIr) {
    const QString que = orden.argumentos.value(0);
    const QString unoMas = orden.argumentos.value(1);
    const QString yOtro = orden.argumentos.value(2);

    // ── verlas ──────────────────────────────────────────────────────────
    if (que == QLatin1String("list")) {
        const QList<Peticion_API> todas = PeticionesGuardadas::todas();
        if (todas.isEmpty())
            return Respuesta::ok(T(Txt::api_ningunaGuardada), QJsonArray());

        QJsonArray lista;
        QString texto;
        for (const Peticion_API& p : todas) {
            lista.append(comoJson(p));
            texto += QStringLiteral("%1  %2 %3\n")
                         .arg(p.nombre, p.verbo, p.direccion);
        }
        return Respuesta::ok(texto.trimmed(), lista);
    }

    // ── los entornos ────────────────────────────────────────────────────
    if (que == QLatin1String("env")) {
        if (unoMas.isEmpty()) {
            QJsonArray lista;
            QString texto;
            for (const Entorno& e : PeticionesGuardadas::entornos()) {
                QJsonObject o;
                o.insert(QStringLiteral("name"), e.nombre);
                o.insert(QStringLiteral("base"), e.base);
                o.insert(QStringLiteral("production"), e.esProduccion);
                lista.append(o);
                texto += QStringLiteral("%1  %2%3\n")
                             .arg(e.nombre, e.base,
                                  e.esProduccion ? QStringLiteral("  [prod]")
                                                 : QString());
            }
            return Respuesta::ok(texto.trimmed(), lista);
        }

        Entorno e = PeticionesGuardadas::entornoPorNombre(unoMas);
        e.nombre = unoMas;
        if (!yOtro.isEmpty()) e.base = yOtro;
        // **La marca es un interruptor, no el nombre.** Así funciona igual con
        // un entorno llamado `prod`, `prd` o `canary`; mirar el nombre sería
        // adivinar, y adivinar mal aquí es disparar un `DELETE` contra el sitio
        // donde están los clientes.
        if (orden.tiene(QStringLiteral("production"))) e.esProduccion = true;
        if (orden.tiene(QStringLiteral("no-production"))) e.esProduccion = false;

        if (!PeticionesGuardadas::ponerEntorno(e))
            return Respuesta::error(T(Txt::api_usaLaConsola), salida::fallo);
        return Respuesta::ok(
            F(Txt::api_entornoGuardado).con(QStringLiteral("cual"), e.nombre));
    }

    // ── la credencial ───────────────────────────────────────────────────
    //
    // El valor **no se enseña nunca**, ni al ponerlo ni después. Y no se pide
    // por la línea de órdenes: lo que se escribe ahí queda en el historial de la
    // consola, que es un archivo de texto.
    if (que == QLatin1String("cred")) {
        if (unoMas.isEmpty())
            return Respuesta::error(T(Txt::api_usaLaConsola), salida::malEscrito);

        if (yOtro.isEmpty()) {
            // Sin valor: se dice si la hay, no cuál es.
            const bool hay = !Credenciales::leer(unoMas).isEmpty();
            QJsonObject datos;
            datos.insert(QStringLiteral("name"), unoMas);
            datos.insert(QStringLiteral("set"), hay);
            return Respuesta::ok(
                hay ? F(Txt::api_credencialPuesta).con(QStringLiteral("cual"), unoMas)
                    : F(Txt::api_credencialNoEsta).con(QStringLiteral("cual"), unoMas),
                datos);
        }

        if (!Credenciales::guardar(unoMas, yOtro))
            return Respuesta::error(T(Txt::api_noSePudoGuardar), salida::fallo);
        return Respuesta::ok(
            F(Txt::api_credencialGuardada).con(QStringLiteral("cual"), unoMas));
    }

    // ── quitarla ────────────────────────────────────────────────────────
    if (que == QLatin1String("rm") || que == QLatin1String("remove")) {
        if (unoMas.isEmpty())
            return Respuesta::error(T(Txt::api_usaLaConsola), salida::malEscrito);
        if (!PeticionesGuardadas::quitar(unoMas))
            return Respuesta::error(
                F(Txt::api_noHayEsa).con(QStringLiteral("cual"), unoMas),
                salida::noEsta);
        return Respuesta::ok(
            F(Txt::api_quitada).con(QStringLiteral("cual"), unoMas));
    }

    // ── dispararla ──────────────────────────────────────────────────────
    if (que == QLatin1String("run")) {
        if (unoMas.isEmpty())
            return Respuesta::error(T(Txt::api_usaLaConsola), salida::malEscrito);

        QString porque;
        const Peticion_API suya = buscarLa(unoMas, &porque);
        if (!suya.vale())
            return Respuesta::error(
                porque.isEmpty()
                    ? F(Txt::api_noHayEsa).con(QStringLiteral("cual"), unoMas)
                    : porque,
                salida::noEsta);

        const QString cualEntorno =
            orden.valor(QStringLiteral("env"), suya.entorno);
        const Entorno donde = PeticionesGuardadas::entornoPorNombre(cualEntorno);
        if (!cualEntorno.isEmpty() && donde.nombre.isEmpty())
            return Respuesta::error(
                F(Txt::api_noHayEseEntorno).con(QStringLiteral("cual"), cualEntorno),
                salida::noEsta);

        const Peticion_API lista = PeticionesGuardadas::comoSeDispara(suya, donde);

        // ── y a dónde va, ahora que ya se sabe ──────────────────────────
        //
        // Quien corre acotado —una macro con su `net(...)`— contesta aquí. Que
        // la petición estuviera guardada no la hace de fiar: guardarla la
        // escribió alguien, y el permiso dice a qué sitios puede ir **esta**
        // macro, no cuáles hay guardados.
        if (puedeIr && !puedeIr(QUrl(lista.direccion).host()))
            return Respuesta::error(
                F(Txt::macro_dominioNoDeclarado)
                    .con(QStringLiteral("donde"), QUrl(lista.direccion).host()),
                salida::fallo);

        // ── lo que cambia cosas no se dispara de un Enter ───────────────
        //
        // La barra entrena a escribir rápido y pulsar Enter sin mirar. Excelente
        // para buscar, peligroso para `DELETE`.
        if (lista.esDeLasQuePreguntan()) {
            const QString resumen = QStringLiteral("%1 %2%3")
                                        .arg(lista.verbo, lista.direccion,
                                             donde.nombre.isEmpty()
                                                 ? QString()
                                                 : QStringLiteral(" · ")
                                                       + donde.nombre);

            // Contra producción **hay que escribir el nombre del entorno**, no
            // un Enter más. Un Enter más es el mismo gesto otra vez, y el gesto
            // es justo lo que hay que romper.
            if (donde.esProduccion) {
                if (orden.valor(QStringLiteral("confirm")).trimmed().compare(
                        donde.nombre.trimmed(), Qt::CaseInsensitive)
                    != 0)
                    return Respuesta::error(
                        F(Txt::api_escribeElEntorno)
                            .con(QStringLiteral("cual"), donde.nombre),
                        salida::fallo);
            } else if (confirmar) {
                if (!confirmar(resumen))
                    return Respuesta::error(T(Txt::api_cortada), salida::fallo);
            } else if (!orden.tiene(QStringLiteral("yes"))) {
                // Sin nadie a quien preguntar —un script—, hace falta decirlo
                // por escrito. Callar y disparar sería lo peor de los dos
                // mundos.
                return Respuesta::error(
                    F(Txt::api_hayQueDecirQueSi).con(QStringLiteral("que"), resumen),
                    salida::fallo);
            }
        }

        QJsonObject manda;
        manda.insert(QStringLiteral("verb"), lista.verbo);
        manda.insert(QStringLiteral("url"), lista.direccion);
        QJsonObject cabeceras;
        for (auto it = lista.cabeceras.constBegin();
             it != lista.cabeceras.constEnd(); ++it)
            cabeceras.insert(it.key(), it.value());
        manda.insert(QStringLiteral("headers"), cabeceras);
        if (!lista.cuerpo.isEmpty())
            manda.insert(QStringLiteral("body"), lista.cuerpo);
        // **El nombre de la credencial, no su valor.** Quien lo resuelve es el
        // proceso que sale, que es el único que lo ve.
        if (!lista.credencial.isEmpty())
            manda.insert(QStringLiteral("cred"), lista.credencial);
        if (!lista.jwt.isEmpty()) {
            manda.insert(QStringLiteral("cred"), lista.jwt);
            manda.insert(QStringLiteral("credScheme"), QStringLiteral("Bearer"));
        }
        manda.insert(QStringLiteral("timeout"),
                     orden.numero(QStringLiteral("timeout"), 30));

        QJsonObject dice;
        QString noSePudo;
        const bool salioBien =
            SalidaALaRed::disparar(manda, &dice, &noSePudo, hayQueCortar);

        // **Al registro: quién, cuándo, verbo, dirección, entorno y código.**
        // El cuerpo no: ahí van datos de clientes.
        RegistroDeAcciones::elDelProceso().apuntar(
            RegistroDeAcciones::Que::Peticion, lista.nombre,
            QStringLiteral("%1 %2 · %3 · %4")
                .arg(lista.verbo, QUrl(lista.direccion).toString(QUrl::RemoveQuery),
                     donde.nombre.isEmpty() ? QStringLiteral("—") : donde.nombre)
                .arg(salioBien ? dice.value(QStringLiteral("code")).toInt() : 0));

        if (!salioBien) return Respuesta::error(noSePudo, salida::fallo);

        const int http = dice.value(QStringLiteral("code")).toInt();
        return Respuesta{codigoSegunElEstado(http),
                         QStringLiteral("%1 · %2 ms · %3")
                             .arg(http)
                             .arg(dice.value(QStringLiteral("ms")).toInt())
                             .arg(Formato::tamano(qint64(
                                 dice.value(QStringLiteral("bytes")).toDouble()))),
                         dice};
    }

    return Respuesta::error(T(Txt::api_usaLaConsola), salida::malEscrito);
}

}  // namespace lemon

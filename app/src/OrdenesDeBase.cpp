#include "OrdenesDeBase.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

#include "EsquemaGuardado.h"
#include "PuenteSql.h"
#include "lemon/Conexiones.h"
#include "lemon/Credenciales.h"
#include "lemon/RegistroDeAcciones.h"
#include "lemon/ReglasDeEscritura.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

QJsonObject comoJson(const Conexion& c, bool esLaPorDefecto) {
    QJsonObject o;
    o.insert(QStringLiteral("name"), c.nombre);
    o.insert(QStringLiteral("engine"), c.motor);
    o.insert(QStringLiteral("server"), c.servidor);
    o.insert(QStringLiteral("database"), c.base);
    o.insert(QStringLiteral("user"), c.usuario);
    // **El nombre de la credencial, jamás su valor.** Esto sale por `--json` y
    // acaba en el registro de un agente de integración continua.
    o.insert(QStringLiteral("credential"), c.credencial);
    o.insert(QStringLiteral("writable"), c.escribible);
    o.insert(QStringLiteral("production"), c.esProduccion);
    o.insert(QStringLiteral("default"), esLaPorDefecto);
    return o;
}

// Cuál es la conexión de la que se habla.
//
// Sin nombre se usa la de por defecto, que es lo que hace útil escribir
// `lemon db query "SELECT 1"` sin más.
bool cual(const QString& nombre, Conexion* fuera, Respuesta* queja) {
    const Conexion c =
        nombre.isEmpty() ? Conexiones::laPorDefecto() : Conexiones::porNombre(nombre);
    if (!c.vale()) {
        *queja = Respuesta::error(
            nombre.isEmpty()
                ? T(Txt::db_ningunaPorDefecto)
                : F(Txt::db_noHayEsa).con(QStringLiteral("cual"), nombre),
            salida::noEsta);
        return false;
    }
    *fuera = c;
    return true;
}

QJsonObject laOrden(const QString& que, const Conexion& c) {
    QJsonObject o;
    o.insert(QStringLiteral("do"), que);
    o.insert(QStringLiteral("conn"), c.aJson());
    return o;
}

}  // namespace

QString OrdenesDeBase::credencialDe(const QString& conexion) {
    return QStringLiteral("db-") + conexion.trimmed().toLower();
}

Respuesta OrdenesDeBase::atender(const Peticion& orden,
                                 const std::function<bool()>& hayQueCortar) {
    const QString que = orden.argumentos.value(0);
    const QString unoMas = orden.argumentos.value(1);
    const QString yOtro = orden.argumentos.value(2);

    // ── guardar una ─────────────────────────────────────────────────────
    if (que == QLatin1String("add")) {
        if (unoMas.isEmpty())
            return Respuesta::error(T(Txt::db_usaLaConsola), salida::malEscrito);
        if (yOtro.isEmpty())
            return Respuesta::error(T(Txt::db_faltaLaCadena), salida::malEscrito);

        QString clave;
        Conexion c = Conexiones::desdeCadena(yOtro, &clave);
        c.nombre = unoMas;
        // **Los dos interruptores, apagados salvo que se pidan.** De fábrica
        // toda conexión es de solo lectura: un `UPDATE` disparado desde una
        // barra que entrena a pulsar Enter sin mirar es peor que cualquier
        // `DELETE` por HTTP.
        c.escribible = orden.tiene(QStringLiteral("writable"));
        c.esProduccion = orden.tiene(QStringLiteral("production"));
        if (c.comoLoLlamaQt().isEmpty())
            return Respuesta::error(T(Txt::db_noSeEntiendeLaCadena),
                                    salida::malEscrito);

        // **La contraseña al Almacén, y solo su nombre a la configuración.**
        // Un archivo con una contraseña de producción termina en un repositorio
        // en dos semanas. Es la misma regla que las credenciales de la fase F.
        QString aviso;
        if (!clave.isEmpty()) {
            c.credencial = credencialDe(c.nombre);
            Credenciales::guardar(c.credencial, clave);
            aviso = QLatin1Char('\n')
                    + F(Txt::db_contrasenaGuardada)
                          .con(QStringLiteral("cual"), c.credencial);
        }

        if (!Conexiones::poner(c))
            return Respuesta::error(T(Txt::db_noSeEntiendeLaCadena), salida::fallo);

        // La primera que se guarda es la de por defecto: nadie quiere escribir
        // un nombre cuando solo hay uno.
        if (Conexiones::todas().size() == 1)
            Conexiones::establecerLaPorDefecta(c.nombre);

        return Respuesta::ok(
            F(Txt::db_guardada).con(QStringLiteral("cual"), c.nombre) + aviso,
            comoJson(c, Conexiones::laPorDefecto().nombre == c.nombre));
    }

    // ── verlas ──────────────────────────────────────────────────────────
    if (que == QLatin1String("list")) {
        const QList<Conexion> todas = Conexiones::todas();
        if (todas.isEmpty())
            return Respuesta::ok(T(Txt::db_ningunaGuardada), QJsonArray());

        const QString porDefecto = Conexiones::laPorDefecto().nombre;
        QJsonArray lista;
        QString texto;
        for (const Conexion& c : todas) {
            const bool esLa = c.nombre == porDefecto;
            lista.append(comoJson(c, esLa));
            texto += QStringLiteral("%1%2  %3  %4%5%6\n")
                         .arg(esLa ? QStringLiteral("* ") : QStringLiteral("  "),
                              c.nombre, c.motor,
                              c.base.isEmpty() ? c.servidor : c.base,
                              c.escribible ? QStringLiteral("  [rw]")
                                           : QStringLiteral("  [ro]"),
                              c.esProduccion ? QStringLiteral("  [prod]")
                                             : QString());
        }
        return Respuesta::ok(texto.trimmed(), lista);
    }

    // ── quitarla ────────────────────────────────────────────────────────
    if (que == QLatin1String("rm") || que == QLatin1String("remove")) {
        if (unoMas.isEmpty())
            return Respuesta::error(T(Txt::db_usaLaConsola), salida::malEscrito);
        if (!Conexiones::quitar(unoMas))
            return Respuesta::error(
                F(Txt::db_noEstaba).con(QStringLiteral("cual"), unoMas),
                salida::noEsta);
        // Y su esquema se va con ella: una lista de nombres de tablas de una
        // base que ya no está configurada no es de nadie.
        EsquemaGuardado::olvidar(unoMas);
        return Respuesta::ok(F(Txt::db_quitada).con(QStringLiteral("cual"), unoMas));
    }

    // ── volver a mirar qué tablas hay ─────────────────────────
    //
    // **A mano, nunca sola.** Una base que se despierta cada cinco minutos para
    // que alguien pueda buscar una columna es una base que su administrador
    // acaba capando.
    if (que == QLatin1String("refresh")) {
        Conexion c;
        Respuesta queja;
        if (!cual(unoMas, &c, &queja)) return queja;

        QString porque;
        const int cuantas = EsquemaGuardado::refrescar(c.nombre, &porque);
        if (cuantas < 0)
            return Respuesta::error(
                porque.isEmpty() ? T(Txt::db_sinRespuesta) : porque, salida::fallo);

        QJsonObject datos = comoJson(c, false);
        datos.insert(QStringLiteral("tables"), cuantas);
        return Respuesta::ok(F(Txt::db_esquemaGuardado, cuantas)
                                 .con(QStringLiteral("n"), cuantas)
                                 .con(QStringLiteral("cual"), c.nombre),
                             datos);
    }

    // ── cuál es la de siempre ───────────────────────────────────────────
    if (que == QLatin1String("default")) {
        if (unoMas.isEmpty()) {
            const Conexion c = Conexiones::laPorDefecto();
            if (!c.vale())
                return Respuesta::error(T(Txt::db_ningunaPorDefecto), salida::noEsta);
            return Respuesta::ok(c.nombre, comoJson(c, true));
        }
        if (!Conexiones::establecerLaPorDefecta(unoMas))
            return Respuesta::error(
                F(Txt::db_noHayEsa).con(QStringLiteral("cual"), unoMas),
                salida::noEsta);
        return Respuesta::ok(
            F(Txt::db_ahoraPorDefecto).con(QStringLiteral("cual"), unoMas));
    }

    // ── ¿contesta? ──────────────────────────────────────────────────────
    if (que == QLatin1String("test")) {
        Conexion c;
        Respuesta queja;
        if (!cual(unoMas, &c, &queja)) return queja;

        // Se pregunta por el esquema y no solo por la conexión: abrir un socket
        // y no preguntar nada dice «contesta» de un servidor que quizá no deja
        // ver una sola tabla con este usuario. Lo que hay que saber es si se
        // puede **trabajar**, no si el puerto está abierto.
        QJsonObject dice;
        QString porque;
        QElapsedTimer reloj;
        reloj.start();
        if (!PuenteSql::hablar(laOrden(QStringLiteral("schema"), c), &dice, &porque,
                               hayQueCortar, 30000))
            return Respuesta::error(porque, salida::fallo);

        const int cuantas = int(dice.value(QStringLiteral("tables")).toArray().size());
        const int ms = int(reloj.elapsed());
        QJsonObject datos = comoJson(c, false);
        datos.insert(QStringLiteral("tables"), cuantas);
        datos.insert(QStringLiteral("ms"), ms);
        return Respuesta::ok(F(Txt::db_conecta, cuantas)
                                 .con(QStringLiteral("n"), cuantas)
                                 .con(QStringLiteral("ms"), ms),
                             datos);
    }

    // ── qué hay dentro ──────────────────────────────────────────────────
    if (que == QLatin1String("schema")) {
        Conexion c;
        Respuesta queja;
        if (!cual(unoMas, &c, &queja)) return queja;

        QJsonObject pide = laOrden(QStringLiteral("schema"), c);
        if (!yOtro.isEmpty()) pide.insert(QStringLiteral("table"), yOtro);

        QJsonObject dice;
        QString porque;
        if (!PuenteSql::hablar(pide, &dice, &porque, hayQueCortar, 60000))
            return Respuesta::error(porque, salida::fallo);

        QString texto;
        if (dice.contains(QStringLiteral("tables"))) {
            for (const QJsonValue& v : dice.value(QStringLiteral("tables")).toArray())
                texto += v.toString() + QLatin1Char('\n');
        } else {
            const QStringList clave = [&] {
                QStringList k;
                for (const QJsonValue& v : dice.value(QStringLiteral("key")).toArray())
                    k.append(v.toString());
                return k;
            }();
            for (const QJsonValue& v :
                 dice.value(QStringLiteral("columns")).toArray()) {
                const QJsonObject col = v.toObject();
                const QString nombre = col.value(QStringLiteral("name")).toString();
                texto += QStringLiteral("%1%2  %3%4\n")
                             .arg(clave.contains(nombre) ? QStringLiteral("* ")
                                                         : QStringLiteral("  "),
                                  nombre,
                                  col.value(QStringLiteral("type")).toString(),
                                  col.value(QStringLiteral("nullable")).toBool()
                                      ? QString()
                                      : QStringLiteral("  NOT NULL"));
            }
        }
        return Respuesta::ok(texto.trimmed(), dice);
    }

    // ── preguntar ───────────────────────────────────────────────────────
    if (que == QLatin1String("query")) {
        // Con un solo argumento **es la consulta**, contra la de por defecto:
        // `lemon db query "SELECT 1"`. Con dos, el primero es la conexión.
        const QString nombre = yOtro.isEmpty() ? QString() : unoMas;
        const QString sql = yOtro.isEmpty() ? unoMas : yOtro;

        if (sql.isEmpty())
            return Respuesta::error(T(Txt::db_faltaElSql), salida::malEscrito);

        Conexion c;
        Respuesta queja;
        if (!cual(nombre, &c, &queja)) return queja;

        // **Las reglas se miran aquí también.**
        //
        // El proceso las mira otra vez —quien escriba en la tubería a mano se
        // encuentra lo mismo—, pero decirlo aquí es lo que permite contestar en
        // llano y en el idioma de quien pregunta, en vez de repetir la frase que
        // venga por la tubería.
        using V = ReglasDeEscritura::Veredicto;
        const V veredicto = ReglasDeEscritura::mirar(
            sql, c.escribible, c.esProduccion, c.nombre,
            orden.valor(QStringLiteral("confirm")));
        if (veredicto == V::NoEsEscribible)
            return Respuesta::error(
                F(Txt::db_esDeSoloLectura).con(QStringLiteral("cual"), c.nombre),
                salida::fallo);
        if (veredicto == V::SinWhere)
            return Respuesta::error(T(Txt::db_sinWhere), salida::fallo);
        if (veredicto == V::FaltaConfirmar)
            return Respuesta::error(
                F(Txt::db_escribeElNombre).con(QStringLiteral("cual"), c.nombre),
                salida::fallo);

        QJsonObject pide = laOrden(QStringLiteral("query"), c);
        pide.insert(QStringLiteral("sql"), sql);
        pide.insert(QStringLiteral("limit"),
                    orden.numero(QStringLiteral("limit"), 200));
        if (orden.tiene(QStringLiteral("confirm")))
            pide.insert(QStringLiteral("confirm"),
                        orden.valor(QStringLiteral("confirm")));

        QJsonObject dice;
        QString porque;
        const bool salioBien =
            PuenteSql::hablar(pide, &dice, &porque, hayQueCortar, 0);

        // **Al registro va lo que se hizo, nunca lo que devolvió.**
        //
        // Quién, cuándo, qué conexión y qué sentencia: eso es lo que hace falta
        // para saber quién tocó qué. Las filas son datos de clientes y no tienen
        // por qué estar en un archivo de registro.
        //
        // La sentencia va **desnuda**: sin comentarios y sin el contenido de
        // las cadenas. Un `WHERE cedula = '1098765'` en un registro es el dato
        // del cliente escrito en un archivo, que es justo lo que no puede pasar.
        RegistroDeAcciones::elDelProceso().apuntar(
            RegistroDeAcciones::Que::Consulta, c.nombre,
            QStringLiteral("%1 · %2 · %3 filas · %4")
                .arg(ReglasDeEscritura::desnuda(sql),
                     ReglasDeEscritura::escribe(sql) ? QStringLiteral("escribe")
                                                     : QStringLiteral("lee"))
                .arg(salioBien ? dice.value(QStringLiteral("rows")).toArray().size()
                               : 0)
                .arg(salioBien ? QStringLiteral("ok") : porque));

        if (!salioBien) return Respuesta::error(porque, salida::fallo);

        const QJsonArray filas = dice.value(QStringLiteral("rows")).toArray();
        const QJsonArray columnas = dice.value(QStringLiteral("columns")).toArray();
        const int ms = dice.value(QStringLiteral("ms")).toInt();

        QString texto;
        QStringList cabecera;
        for (const QJsonValue& v : columnas) cabecera.append(v.toString());
        if (!cabecera.isEmpty())
            texto += cabecera.join(QStringLiteral("\t")) + QLatin1Char('\n');
        for (const QJsonValue& v : filas) {
            QStringList celdas;
            for (const QJsonValue& celda : v.toArray())
                celdas.append(celda.isNull() ? QStringLiteral("NULL")
                                             : celda.toVariant().toString());
            texto += celdas.join(QStringLiteral("\t")) + QLatin1Char('\n');
        }

        const int cuantas = int(filas.size());
        if (cabecera.isEmpty()) {
            // Una escritura no devuelve filas: lo que importa es a cuántas les
            // dio.
            const int afectadas = dice.value(QStringLiteral("affected")).toInt();
            texto = F(Txt::db_afectadas, afectadas)
                        .con(QStringLiteral("n"), afectadas);
        } else {
            texto += F(Txt::db_filas, cuantas)
                         .con(QStringLiteral("n"), cuantas)
                         .con(QStringLiteral("ms"), ms);
            if (dice.value(QStringLiteral("more")).toBool())
                texto += QLatin1Char('\n')
                         + F(Txt::db_hayMas).con(QStringLiteral("n"), cuantas);
        }
        return Respuesta::ok(texto.trimmed(), dice);
    }

    return Respuesta::error(T(Txt::db_usaLaConsola), salida::malEscrito);
}

}  // namespace lemon

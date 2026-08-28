#include "SinVentana.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QTimer>

#include "AnfitrionDeMacro.h"
#include "Guardadas.h"
#include "Permisos.h"
#include "PuenteDeMacro.h"
#include "Verbos.h"
#include "lemon/Ajustes.h"
#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "lemon/PuentePowerShell.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

QTextStream& fuera() {
    static QTextStream s(stdout);
    return s;
}
QTextStream& mal() {
    static QTextStream s(stderr);
    return s;
}

// Lo que se le concedió a una macro, leído del índice. **Solo leído.**
QSet<Permiso> loConcedido(const Indice& indice, const QString& fuente) {
    QSet<Permiso> tiene;
    for (const QString& n : indice.permisosDeLaMacro(comoSeIdentifica(fuente))) {
        Permiso p = Permiso::Ninguno;
        if (permisoDesdeNombre(n, &p)) tiene.insert(p);
    }
    return tiene;
}

}  // namespace

int macroSinVentana(const Peticion& orden, bool enJson, bool* hecho) {
    if (hecho) *hecho = true;
    const QString que = subordenDeMacro(orden.argumentos.value(0));

    // `stop` y `status` no tienen sentido aquí: sin Lemon residente no hay
    // ninguna macro corriendo a la que parar. Se contesta eso, que es verdad, en
    // vez de fingir que se hizo algo.
    if (que == QLatin1String("stop") || que == QLatin1String("status")) {
        if (enJson) {
            QJsonObject o;
            o.insert(QStringLiteral("code"), int(salida::bien));
            QJsonObject datos;
            datos.insert(QStringLiteral("running"), false);
            datos.insert(QStringLiteral("window"), false);
            o.insert(QStringLiteral("data"), datos);
            fuera() << QString::fromUtf8(
                           QJsonDocument(o).toJson(QJsonDocument::Compact))
                    << QLatin1Char('\n');
        } else {
            fuera() << T(Txt::macro_ningunaCorriendo) << QLatin1Char('\n');
        }
        fuera().flush();
        return salida::bien;
    }

    const bool corre = que == QLatin1String("run");
    const bool lista = que == QLatin1String("list");
    const bool anade = que == QLatin1String("add") || que == QLatin1String("save");
    if (!corre && !lista && !anade) {
        if (hecho) *hecho = false;
        return salida::sinLemon;
    }

    // ── el índice, abierto aquí ─────────────────────────────────────────────
    //
    // Sin él no se sabe qué se le concedió a la macro, y sin eso no se puede
    // decir que no. Se abre el de verdad: una macro lanzada desde un agente de
    // integración continua trabaja sobre las cosas de verdad.
    Indice indice;
    if (!indice.abrir(Indice::rutaPredeterminada())) {
        mal() << T(Txt::macro_sinIndice) << QLatin1Char('\n');
        mal().flush();
        return salida::fallo;
    }

    if (lista) {
        QJsonArray datos;
        QString texto;
        for (const Macro& m : Guardadas::todas()) {
            QJsonObject o;
            o.insert(QStringLiteral("id"), m.id);
            o.insert(QStringLiteral("name"), m.nombre);
            o.insert(QStringLiteral("starred"), indice.esFavorito(m.ruta));
            QJsonArray permisos;
            for (Permiso p : permisosEnOrden())
                if (m.pide.permisos.contains(p)) permisos.append(nombreDePermiso(p));
            o.insert(QStringLiteral("permissions"), permisos);
            datos.append(o);
            texto += m.id + QStringLiteral("  ") + m.nombre + QLatin1Char('\n');
        }
        if (enJson) {
            QJsonObject o;
            o.insert(QStringLiteral("code"), int(salida::bien));
            o.insert(QStringLiteral("data"), datos);
            fuera() << QString::fromUtf8(
                           QJsonDocument(o).toJson(QJsonDocument::Compact))
                    << QLatin1Char('\n');
        } else {
            fuera() << texto.trimmed() << QLatin1Char('\n');
        }
        fuera().flush();
        return salida::bien;
    }

    // ── traerse una macro de un archivo ─────────────────────────────────────
    if (anade) {
        QString fuenteTexto = orden.valor(QStringLiteral("source"));
        QString id = orden.argumentos.value(1);
        if (fuenteTexto.isEmpty() && !id.isEmpty()) {
            // `lemon macro add <archivo.lua>`: el archivo es lo que se trae, y
            // su nombre es la identidad si no se dice otra cosa.
            QFile f(id);
            if (!f.open(QIODevice::ReadOnly)) {
                mal() << F(Txt::macro_noEsta).con(QStringLiteral("ruta"), id)
                      << QLatin1Char('\n');
                mal().flush();
                return salida::noEsta;
            }
            fuenteTexto = QString::fromUtf8(f.readAll());
            id = QFileInfo(id).completeBaseName();
        }
        QString malos;
        const Macro m = Guardadas::guardar(id, fuenteTexto, &malos);
        if (!m.vale()) {
            mal() << F(Txt::macro_noSeReconoce).con(QStringLiteral("cuales"), malos)
                  << QLatin1Char('\n');
            mal().flush();
            return salida::malEscrito;
        }
        fuera() << m.id << QLatin1Char('\n');
        fuera().flush();
        return salida::bien;
    }

    // ── correr ──────────────────────────────────────────────────────────────
    QString fuenteTexto = orden.valor(QStringLiteral("source"));
    if (fuenteTexto.trimmed().isEmpty() && !orden.argumentos.value(1).isEmpty()) {
        const Macro m = Guardadas::porId(orden.argumentos.value(1));
        if (!m.vale()) {
            mal() << F(Txt::macro_noEsta)
                         .con(QStringLiteral("ruta"), orden.argumentos.value(1))
                  << QLatin1Char('\n');
            mal().flush();
            return salida::noEsta;
        }
        fuenteTexto = m.fuente;
    }
    if (fuenteTexto.trimmed().isEmpty()) {
        mal() << F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                       QStringLiteral("lemon macro run <name>"))
              << QLatin1Char('\n');
        mal().flush();
        return salida::malEscrito;
    }

    const LoQuePide pide = loQuePideLaMacro(fuenteTexto);

    // Un permiso mal escrito **no pasa por «no lo tiene»**, aquí tampoco.
    if (!pide.vale()) {
        mal() << F(Txt::macro_noSeReconoce)
                     .con(QStringLiteral("cuales"),
                          pide.noSeReconocen.join(QStringLiteral(", ")))
              << QLatin1Char('\n');
        mal().flush();
        return salida::malEscrito;
    }

    // **Y aquí no se concede nada.**
    const QSet<Permiso> tiene = loConcedido(indice, fuenteTexto);
    QStringList faltan;
    for (Permiso p : permisosEnOrden())
        if (pide.permisos.contains(p) && !tiene.contains(p))
            faltan.append(nombreDePermiso(p));
    if (!faltan.isEmpty()) {
        mal() << F(Txt::macro_hayQueConceder)
                     .con(QStringLiteral("cuales"), faltan.join(QStringLiteral(", ")))
              << QLatin1Char('\n');
        mal().flush();
        return salida::fallo;
    }

    Buscador buscador(indice);
    buscador.recargar();

    AnfitrionDeMacro::Piezas piezas;
    piezas.indice = &indice;
    piezas.buscador = &buscador;

    // Las voces de la consola. `say` y `progress` salen por la salida estándar,
    // que es donde mira quien lanzó esto; `message`, `ask` y `pick_file` no
    // tienen a quien preguntar y contestan lo mismo que con la ventana cerrada.
    AnfitrionDeMacro::Voces voces;
    voces.decir = [](const QString& que) {
        fuera() << que << QLatin1Char('\n');
        fuera().flush();
    };
    voces.avanzar = [](int hechos, int total, const QString& que) {
        fuera() << QStringLiteral("[%1/%2] %3").arg(hechos).arg(total).arg(que)
                << QLatin1Char('\n');
        fuera().flush();
    };

    // `lemon.run` sin ventana: el mismo puente de PowerShell, con la salida
    // por donde mira quien lanzo esto. Lo que no hay aqui es sesion que ensenar,
    // asi que las lineas salen tal cual.
    PuentePowerShell ps;
    voces.ejecutar = [&ps](const QString& comando, QJsonObject* resultado,
                           QString* porque) {
        if (!ps.enMarcha() && !ps.arrancar()) {
            *porque = T(Txt::macro_sinPuente);
            return false;
        }
        // La sesion tarda un momento en estar lista; sin esperarla, el primer
        // comando se pierde y la macro cree que corrio.
        if (!ps.listo()) {
            QEventLoop listo;
            QObject::connect(&ps, &PuentePowerShell::listoCambio, &listo,
                             [&](bool bien) { if (bien) listo.quit(); });
            QTimer::singleShot(15000, &listo, &QEventLoop::quit);
            if (!ps.listo()) listo.exec();
        }

        const qint64 id = ps.ejecutar(comando);
        if (id == 0) {
            *porque = T(Txt::aviso_sesionNoLista);
            return false;
        }

        QString salida;
        int codigo = 0;
        qint64 cuanto = 0;
        bool cortado = false;

        QEventLoop espera;
        QObject::connect(&ps, &PuentePowerShell::linea, &espera,
                         [&](qint64 cual, Corriente, const QString& texto) {
                             if (cual != id) return;
                             if (!salida.isEmpty()) salida += QLatin1Char('\n');
                             salida += texto;
                             fuera() << texto << QLatin1Char('\n');
                             fuera().flush();
                         });
        QObject::connect(&ps, &PuentePowerShell::termino, &espera,
                         [&](qint64 cual, int c, qint64 ms, bool cancelado) {
                             if (cual != id) return;
                             codigo = c;
                             cuanto = ms;
                             cortado = cancelado;
                             espera.quit();
                         });
        espera.exec();

        resultado->insert(QStringLiteral("code"), codigo);
        resultado->insert(QStringLiteral("output"), salida);
        resultado->insert(QStringLiteral("ms"), cuanto);
        resultado->insert(QStringLiteral("cancelled"), cortado);
        return true;
    };

    AnfitrionDeMacro anfitrion(piezas, std::move(voces));
    anfitrion.establecerPermisos(pide.permisos);

    PuenteDeMacro puente;
    puente.establecerAtendedor([&anfitrion](const QString& verbo,
                                           const QJsonObject& args,
                                           QJsonValue* valor, QString* porque) {
        return anfitrion.atender(verbo, args, valor, porque);
    });

    QString valor, porque;
    int linea = 0;
    qint64 cuanto = 0;
    bool acabo = false, bien = false, cortada = false, agotada = false;

    QEventLoop espera;
    QObject::connect(&puente, &PuenteDeMacro::termino, &espera,
                     [&](const QString& v, qint64 ms) {
                         valor = v; cuanto = ms; bien = true; acabo = true;
                         espera.quit();
                     });
    QObject::connect(&puente, &PuenteDeMacro::fallo, &espera,
                     [&](const QString& p, int l, qint64 ms) {
                         porque = p; linea = l; cuanto = ms; acabo = true;
                         espera.quit();
                     });
    QObject::connect(&puente, &PuenteDeMacro::cortada, &espera,
                     [&](qint64 ms) { cuanto = ms; cortada = true; acabo = true;
                                      espera.quit(); });
    QObject::connect(&puente, &PuenteDeMacro::seAgotoElTiempo, &espera,
                     [&](qint64 ms) { cuanto = ms; agotada = true; acabo = true;
                                      espera.quit(); });
    QObject::connect(&puente, &PuenteDeMacro::averia, &espera,
                     [&](const QString& t) { porque = t; acabo = true;
                                             espera.quit(); });

    if (!puente.correr(fuenteTexto)) {
        mal() << T(Txt::macro_noArranco) << QLatin1Char('\n');
        mal().flush();
        return salida::fallo;
    }
    if (!acabo) espera.exec();

    // Una macro que falla siempre dice por qué.
    if (!acabo)
        porque = QStringLiteral("la macro acabo sin decir como (%1 ms)").arg(cuanto);
    else if (!bien && !cortada && !agotada && porque.trimmed().isEmpty())
        porque = T(Txt::macro_seCayo);

    const int codigo = bien ? salida::bien : salida::fallo;
    if (enJson) {
        QJsonObject o;
        o.insert(QStringLiteral("code"), codigo);
        QJsonObject datos;
        datos.insert(QStringLiteral("ms"), cuanto);
        datos.insert(QStringLiteral("window"), false);
        if (bien && !valor.isEmpty()) datos.insert(QStringLiteral("value"), valor);
        if (!bien) {
            datos.insert(QStringLiteral("why"), porque);
            if (linea > 0) datos.insert(QStringLiteral("line"), linea);
        }
        o.insert(QStringLiteral("data"), datos);
        fuera() << QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact))
                << QLatin1Char('\n');
        fuera().flush();
        return codigo;
    }

    if (bien) {
        if (!valor.isEmpty()) fuera() << valor << QLatin1Char('\n');
        fuera().flush();
        return salida::bien;
    }
    mal() << (cortada ? T(Txt::macro_cortada)
                      : agotada ? T(Txt::macro_seAgoto)
                                : linea > 0
                                      ? QString(F(Txt::macro_falloEnLinea)
                                                    .con(QStringLiteral("n"), linea)
                                                    .con(QStringLiteral("porque"),
                                                         porque))
                                      : porque)
          << QLatin1Char('\n');
    mal().flush();
    return salida::fallo;
}

}  // namespace lemon

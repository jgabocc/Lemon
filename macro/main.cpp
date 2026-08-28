// `lemon-macro.exe` — el proceso donde corre una macro.
//
// Un proceso más, hermano del indexador y del puente de comandos. Recibe la
// macro por su entrada, va contando por su salida en NDJSON —una línea de JSON
// por mensaje, las mismas que ya entiende `VistaComandos`— y se muere cuando
// termina o cuando lo cortan.
//
// **Una macro nunca corre dentro de Lemon** (`MACROS.md` §2, regla 1). Un bucle
// infinito, una macro que se equivoca, una que se come la memoria: nada de eso
// puede congelar la ventana ni tirar Lemon. Aquí abajo puede pasar cualquier
// cosa y arriba no se nota.
//
// Y por lo mismo, esto **no enlaza `lemon-core`**. No tiene el índice abierto,
// no sabe dónde vive la configuración y no tiene con qué tocar nada: aunque
// alguien lograra escapar del intérprete, el proceso donde está no tiene manos.
// Cada verbo **pide**; Lemon hace.
//
// Lo que entra, una línea por mensaje:
//     {"do":"run","source":"2+2"}
//     {"do":"stop"}
//     {"reply":7,"ok":true,"value":[...]}
//
// Lo que sale:
//     {"ready":true}
//     {"ask":7,"verb":"search","args":{"1":"*.pdf"}}
//     {"done":true,"value":"4","ms":0}
//     {"failed":true,"why":"...","line":3,"ms":12}
//     {"cut":true,"ms":210}
//     {"timedout":true,"ms":1800000}
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>

#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <string>

#include "Interprete.h"

namespace {

// La salida, línea a línea y sin acumular.
//
// Cada mensaje se suelta en el acto: quien está mirando quiere saber que la
// macro sigue viva, no enterarse de todo al final.
std::mutex laBoca;

void decir(const QJsonObject& que) {
    const QByteArray linea =
        QJsonDocument(que).toJson(QJsonDocument::Compact) + '\n';
    std::lock_guard<std::mutex> cerrado(laBoca);
    std::fwrite(linea.constData(), 1, size_t(linea.size()), stdout);
    std::fflush(stdout);
}

// El buzón: donde el hilo que escucha deja la respuesta que espera el que corre.
//
// Hacen falta dos hilos porque el que corre la macro está **dentro** de
// `lua_pcall` cuando pide algo: no puede leer su propia entrada. Sin esto, un
// verbo se quedaría esperando una respuesta que nadie va a recoger.
struct Buzon {
    std::mutex llave;
    std::condition_variable timbre;
    qint64 esperando = 0;     // el número de la petición que se aguarda
    bool llego = false;
    QJsonObject respuesta;
    std::atomic<bool> cerrado{false};   // se fue quien contestaba
};

Buzon elBuzon;

class Escucha : public QThread {
public:
    explicit Escucha(lemon::Interprete* quien) : m_quien(quien) {}

    void run() override {
        std::string linea;
        while (std::getline(std::cin, linea)) {
            const QJsonObject o =
                QJsonDocument::fromJson(QByteArray::fromStdString(linea)).object();

            if (o.value(QStringLiteral("do")).toString() == QLatin1String("stop")) {
                m_quien->pedirQuePare();
                // Y se despierta al que espere una respuesta, que si no se
                // quedaría ahí para siempre.
                {
                    std::lock_guard<std::mutex> c(elBuzon.llave);
                    elBuzon.cerrado.store(true);
                }
                elBuzon.timbre.notify_all();
                continue;
            }

            if (o.contains(QStringLiteral("reply"))) {
                {
                    std::lock_guard<std::mutex> c(elBuzon.llave);
                    if (qint64(o.value(QStringLiteral("reply")).toDouble())
                        == elBuzon.esperando) {
                        elBuzon.respuesta = o;
                        elBuzon.llego = true;
                    }
                }
                elBuzon.timbre.notify_all();
            }
        }

        // Se cerró la entrada. Eso significa **que no van a llegar más
        // órdenes**, no que haya que abandonar el trabajo: un lanzador que
        // escribe la macro y cierra su extremo es perfectamente legítimo, y
        // cortarle la macro por eso la haría imposible de correr así.
        //
        // Que un Lemon que se va se lleve por delante la macro que dejó
        // corriendo es cosa suya y está escrito en `MACROS.md` §11.3: mata el
        // proceso. Aquí no se adivina.
        //
        // Lo que sí hay que hacer es despertar a quien esté esperando una
        // respuesta: por ahí ya no va a llegar ninguna.
        {
            std::lock_guard<std::mutex> c(elBuzon.llave);
            elBuzon.cerrado.store(true);
        }
        elBuzon.timbre.notify_all();
    }

private:
    lemon::Interprete* m_quien;
};

// El cartero de verdad: escribe la petición y espera su respuesta.
bool porLaTuberia(const QString& verbo, const QJsonObject& argumentos,
                  QJsonValue* valor, QString* porque) {
    static std::atomic<qint64> siguiente{1};
    const qint64 id = siguiente.fetch_add(1);

    std::unique_lock<std::mutex> c(elBuzon.llave);
    if (elBuzon.cerrado.load()) {
        if (porque) *porque = QStringLiteral("Lemon ya no esta escuchando");
        return false;
    }
    elBuzon.esperando = id;
    elBuzon.llego = false;
    c.unlock();

    QJsonObject peticion;
    peticion.insert(QStringLiteral("ask"), id);
    peticion.insert(QStringLiteral("verb"), verbo);
    peticion.insert(QStringLiteral("args"), argumentos);
    decir(peticion);

    c.lock();
    elBuzon.timbre.wait(c, [] { return elBuzon.llego || elBuzon.cerrado.load(); });
    if (!elBuzon.llego) {
        if (porque) *porque = QStringLiteral("Lemon ya no esta escuchando");
        return false;
    }
    const QJsonObject r = elBuzon.respuesta;
    elBuzon.llego = false;
    c.unlock();

    if (!r.value(QStringLiteral("ok")).toBool()) {
        if (porque) *porque = r.value(QStringLiteral("why")).toString();
        return false;
    }
    if (valor) *valor = r.value(QStringLiteral("value"));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    lemon::Interprete interprete;
    if (!interprete.vale()) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("no se pudo montar el interprete")}});
        return 1;
    }
    interprete.establecerCartero(porLaTuberia);

    // ── solo revisar ───────────────────────────────────────────
    //
    // `lemon-macro --revisar` lee la macro entera por su entrada, dice si
    // compila y se muere. **No ejecuta nada**, asi que el editor puede llamarlo
    // mientras alguien escribe sin que revisar una macro que borra el disco
    // borre nada.
    //
    // Va aqui y no en la ventana porque Lua vive solo en este proceso
    // (`MACROS.md` §3), y eso no se relaja para que el editor subraye antes.
    for (int n = 1; n < argc; ++n) {
        if (QString::fromLocal8Bit(argv[n]) != QLatin1String("--revisar")) continue;

        std::string todo, linea;
        while (std::getline(std::cin, linea)) {
            todo += linea;
            todo += '\n';
        }
        const lemon::Interprete::Resultado r =
            interprete.revisar(QString::fromUtf8(todo.c_str()));
        decir({{QStringLiteral("checked"), true},
               {QStringLiteral("ok"), r.bien},
               {QStringLiteral("why"), r.porque},
               {QStringLiteral("line"), r.linea}});
        return r.bien ? 0 : 3;
    }

    // El tope, por si quien lanza quiere otro. De fábrica, treinta minutos.
    for (int n = 1; n + 1 < argc; ++n) {
        if (QString::fromLocal8Bit(argv[n]) == QLatin1String("--tope"))
            interprete.establecerTope(QString::fromLocal8Bit(argv[n + 1]).toInt());
    }

    // La primera línea trae la macro. Se lee aquí, en el hilo principal, porque
    // hasta que no llega no hay nada que escuchar.
    std::string primera;
    if (!std::getline(std::cin, primera)) return 0;

    const QJsonObject orden =
        QJsonDocument::fromJson(QByteArray::fromStdString(primera)).object();
    if (orden.value(QStringLiteral("do")).toString() != QLatin1String("run")) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("se esperaba «run»")}});
        return 2;
    }

    // Lo que le dan de fuera, si le dieron algo. Va antes de arrancar: una
    // macro no puede recibir argumentos a mitad.
    interprete.establecerEntrada(orden.value(QStringLiteral("input")).toObject());

    decir({{QStringLiteral("ready"), true}});

    Escucha escucha(&interprete);
    escucha.start();

    const lemon::Interprete::Resultado r =
        interprete.correr(orden.value(QStringLiteral("source")).toString());

    // La macro acabó: el que escucha ya no hace falta. Está parado en `getline`,
    // así que se le da un momento y si no vuelve se sigue igual — el proceso se
    // muere entero a continuación.
    escucha.requestInterruption();
    if (!escucha.wait(200)) escucha.terminate();

    QJsonObject fin;
    fin.insert(QStringLiteral("ms"), r.ms);
    if (r.cortada) {
        fin.insert(QStringLiteral("cut"), true);
    } else if (r.seAgotoElTiempo) {
        fin.insert(QStringLiteral("timedout"), true);
        fin.insert(QStringLiteral("why"), r.porque);
    } else if (r.bien) {
        fin.insert(QStringLiteral("done"), true);
        if (!r.valor.isEmpty()) fin.insert(QStringLiteral("value"), r.valor);
    } else {
        fin.insert(QStringLiteral("failed"), true);
        fin.insert(QStringLiteral("why"), r.porque);
        if (r.linea > 0) fin.insert(QStringLiteral("line"), r.linea);
    }
    decir(fin);

    return r.bien ? 0 : 1;
}

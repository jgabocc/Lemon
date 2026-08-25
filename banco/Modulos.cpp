// Los módulos del banco, uno por motor.
//
// **Un módulo se registra a sí mismo.** Añadir uno es escribir su función y
// llamar a `Banco::registrar`: no hay lista que tocar, y por eso no hay lista
// que se quede vieja. Es la misma lección que las carpetas del barrido de red,
// que salen del CMake y no de una lista escrita a mano.
//
// ── qué está aquí y qué no ──────────────────────────────────────────────────
//
// Aquí están los motores que **no necesitan ventana**: el índice, la búsqueda,
// el contenido, las macros, las peticiones, las bases de datos, el puente y los
// patrones. Se pueden correr desde la consola, que es donde se va a correr esto
// la mayoría de las veces.
//
// Los que sí la necesitan —la ventana en sí, los iconos y las miniaturas— se
// registran desde `lemon-app`, y `lemon bench` lo dice cuando se piden sin ella
// en vez de dar una cifra inventada.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The benchmark's modules, one per engine. **A module registers itself**: there
// is no list to touch, so there is no list to go stale.
#include <QDir>
#include <QElapsedTimer>
#include <QTemporaryDir>

#include "Banco.h"
#include "GeneradorDeRutas.h"
#include "lemon/Buscador.h"
#include "lemon/Indice.h"
#include "lemon/PatronesReservados.h"
#include "lemon/ProgresoDeTexto.h"

namespace lemon {
namespace {

// Cuántas entradas lleva el disco de mentira del banco.
//
// **Setecientas mil**, que es donde está el equipo de trabajo con el que se
// contrastó el generador. Las curvas —100 000 a 2 000 000— son otra cosa y van
// en su propia medición, porque generar dos millones cuesta minutos y no se
// puede pagar en cada vuelta.
constexpr int kCuantasDelBanco = 700000;

// El índice del banco, montado una vez. Un módulo que se monta el suyo en cada
// medición mide el montaje, no lo que dice medir.
struct ElDisco {
    QTemporaryDir donde;
    Indice indice;
    QList<Entrada> entradas;
    bool listo = false;
};

ElDisco& elDisco() {
    static ElDisco suyo;
    if (suyo.listo) return suyo;
    if (!suyo.donde.isValid()) return suyo;

    suyo.entradas = pruebas::generarDisco(kCuantasDelBanco);
    if (!suyo.indice.abrir(QDir(suyo.donde.path()).filePath(
            QStringLiteral("banco.db"))))
        return suyo;

    suyo.indice.comenzarLote();
    for (const Entrada& e : suyo.entradas) suyo.indice.anadir(e);
    suyo.indice.terminarLote();
    suyo.listo = true;
    return suyo;
}

// ── el índice ───────────────────────────────────────────────────────────────

QList<Medicion> elModuloDelIndice() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("indice");

    // Alta en lote: lo que cuesta meter cien mil entradas de golpe, que es lo
    // que hace un escaneo.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("alta en lote de 100 000"),
        QStringLiteral("ms"),
        [] {
            QTemporaryDir dir;
            if (!dir.isValid()) return 0.0;
            Indice i;
            if (!i.abrir(QDir(dir.path()).filePath(QStringLiteral("x.db"))))
                return 0.0;
            const QList<Entrada> cuales = pruebas::generarDisco(100000);

            QElapsedTimer reloj;
            reloj.start();
            i.comenzarLote();
            for (const Entrada& e : cuales) i.anadir(e);
            i.terminarLote();
            return double(reloj.nsecsElapsed()) / 1e6;
        },
        // Dos muestras y no mas: cada una monta un indice de cien mil entradas
        // desde cero, y eso cuesta segundos. Un banco que tarda diez minutos es
        // un banco que nadie corre.
        2));

    // Y cuánto ocupa por millón, que es lo que decide si cabe en un equipo.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("tamaño por millon de entradas"),
        QStringLiteral("MB"),
        [] {
            ElDisco& d = elDisco();
            if (!d.listo) return 0.0;
            const QString archivo =
                QDir(d.donde.path()).filePath(QStringLiteral("banco.db"));
            const double mb = double(QFileInfo(archivo).size()) / (1024.0 * 1024.0);
            return mb / double(kCuantasDelBanco) * 1e6;
        },
        1));

    return fuera;
}

// ── la búsqueda ─────────────────────────────────────────────────────────────

QList<Medicion> elModuloDeLaBusqueda() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("busqueda");

    ElDisco& d = elDisco();
    if (!d.listo) return fuera;

    static Buscador* buscador = nullptr;
    if (!buscador) {
        buscador = new Buscador(d.indice);
        buscador->recargar();
    }

    // **El límite es la promesa de `Lemon.md` §4**: escribir se siente
    // instantáneo, y eso son 30 ms por tecla. Sin el límite escrito, una cifra
    // es un número; con él, es una cifra que se está acercando a algo.
    struct Cual {
        const char* nombre;
        const char* texto;
    };
    const Cual cuales[] = {
        {"una letra", "e"},
        {"tres letras", "gar"},
        {"una palabra", "garita"},
        {"una palabra rara", "plantilla"},
        {"con comodines", "*.jpg"},
    };

    for (const Cual& c : cuales) {
        fuera.append(Banco::medir(
            modulo,
            QStringLiteral("buscar «%1» sobre %2")
                .arg(QString::fromLatin1(c.texto))
                .arg(kCuantasDelBanco),
            [c] {
                Consulta q;
                q.texto = QString::fromLatin1(c.texto);
                q.limite = 40;
                q.comodines = true;
                buscador->buscar(q);
            },
            9, /*limite=*/30.0));
    }

    // ── lo que cuesta tener el buscador en pie ──────────────────
    //
    // **Esto faltaba, y por eso se apunta.** Los cajones se construyen al cargar,
    // y buscar mas rapido a cambio de tardar en abrir no es un cambio bueno: es
    // el gasto mudado de sitio. Sin esta cifra, la mudanza no se ve.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("cargar el buscador en memoria"),
        QStringLiteral("ms"),
        [&d] {
            QElapsedTimer reloj;
            reloj.start();
            Buscador suyo(d.indice);
            suyo.recargar();
            return double(reloj.nsecsElapsed()) / 1e6;
        },
        3));

    // ── y cómo crece con el disco ─────────────────────────────
    //
    // Una cifra sola no dice si el problema está resuelto o solo aplazado: lo
    // que importó siempre no era cuánto tarda hoy, era **cuánto más tardará en un
    // disco mayor**. Las mismas consultas sobre un cuarto de disco contestan eso
    // y no hay que creerse a nadie.
    //
    // Con tres letras se va al cajón y el tamaño del disco no debería notarse.
    // Con una letra no hay cajón y deberia seguir creciendo: está aquí para que
    // se vea, no para que se olvide.
    static Buscador* pequeno = nullptr;
    static QTemporaryDir* dirPequeno = nullptr;
    static Indice* indicePequeno = nullptr;
    constexpr int kUnCuarto = kCuantasDelBanco / 4;

    if (!pequeno) {
        dirPequeno = new QTemporaryDir();
        if (dirPequeno->isValid()) {
            indicePequeno = new Indice();
            if (indicePequeno->abrir(QDir(dirPequeno->path())
                                         .filePath(QStringLiteral("cuarto.db")))) {
                indicePequeno->comenzarLote();
                for (const Entrada& e : pruebas::generarDisco(kUnCuarto))
                    indicePequeno->anadir(e);
                indicePequeno->terminarLote();
                pequeno = new Buscador(*indicePequeno);
                pequeno->recargar();
            }
        }
    }

    if (pequeno) {
        for (const char* texto : {"e", "garita"}) {
            fuera.append(Banco::medir(
                modulo,
                QStringLiteral("buscar «%1» sobre %2")
                    .arg(QString::fromLatin1(texto))
                    .arg(kUnCuarto),
                [texto] {
                    Consulta q;
                    q.texto = QString::fromLatin1(texto);
                    q.limite = 40;
                    q.comodines = true;
                    pequeno->buscar(q);
                },
                9, /*limite=*/30.0));
        }
    }

    return fuera;
}

// ── el contenido ────────────────────────────────────────────────────────────

QList<Medicion> elModuloDelContenido() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("contenido");

    // Un archivo de texto de verdad, escrito una vez.
    static QTemporaryDir* dir = nullptr;
    static QString archivo;
    if (!dir) {
        dir = new QTemporaryDir;
        archivo = QDir(dir->path()).filePath(QStringLiteral("gordo.txt"));
        QFile f(archivo);
        if (f.open(QIODevice::WriteOnly)) {
            QByteArray linea =
                "una linea con palabras de las que se buscan dentro de un archivo\n";
            for (int n = 0; n < 20000; ++n) f.write(linea);
        }
    }

    fuera.append(Banco::medir(
        modulo, QStringLiteral("leer por dentro 1,2 MB"),
        [] {
            QFile f(archivo);
            if (!f.open(QIODevice::ReadOnly)) return;
            const QByteArray todo = f.readAll();
            // Lo que de verdad cuesta: buscar dentro, no leer.
            (void)todo.contains("plantilla");
        },
        7));

    return fuera;
}

// ── la auditoría y los patrones ─────────────────────────────────────────────

QList<Medicion> elModuloDeLosPatrones() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("patrones");

    static PatronesReservados* patrones = nullptr;
    if (!patrones) {
        patrones = new PatronesReservados;
        // **Con los patrones puestos.** Encendido y sin patrones no mira nada, y
        // la medicion salia en 0,00 ms para diez megas: una cifra que no media
        // el escaneo, medía la salida temprana. Es el mismo fallo de siempre con
        // otra cara.
        patrones->establecerPatrones(PatronesReservados::losDeSerie());
        patrones->establecerEncendido(true);
    }

    struct Cual {
        const char* nombre;
        int cuantos;
    };
    const Cual cuales[] = {{"1 KB", 1024}, {"100 KB", 100 * 1024},
                           {"10 MB", 10 * 1024 * 1024}};

    for (const Cual& c : cuales) {
        // **Del tamano que dice ser**, y con texto de verdad.
        //
        // Estaba dividido entre 64 —«10 MB» eran 160 KB— y era un millon de
        // equis seguidas. Lo segundo importa mas que lo primero: sobre una
        // tirada larga de un solo caracter, uno de los patrones se dispara y la
        // medicion pasa de milisegundos a minutos. Eso es un hallazgo y esta
        // apuntado en `PROGRESS.md`; lo que el banco tiene que medir aqui es lo
        // que pasa **normalmente**, que es prosa.
        QString texto;
        texto.reserve(c.cuantos);
        while (texto.size() < c.cuantos)
            texto += QStringLiteral("el informe de mayo, revisado y aprobado. ");
        fuera.append(Banco::medir(
            modulo,
            QStringLiteral("mirar %1 con todos los patrones")
                .arg(QString::fromLatin1(c.nombre)),
            [texto] { (void)patrones->queReconoce(texto); }, 5,
            // El límite: mirar diez megas no puede costar más de lo que cuesta
            // copiarlos. Medido en la fase D2: 48 ms.
            c.cuantos > 1024 * 1024 ? 60.0 : 0.0));
    }
    // ── y el caso que no es prosa ─────────────────────────────
    //
    // Una tirada larga de un solo caracter —un volcado en hexadecimal, un
    // base64, una columna pegada de una hoja— no es prosa, y cuesta **otra
    // cosa**. Se mide a un tamano que se pueda medir: a diez megas de esto el
    // escaneo se va a minutos, y eso, en un portapapeles, es Lemon colgado.
    //
    // Va aqui y no en un comentario porque una cifra en el banco se compara con
    // la de la semana que viene, y una frase no.
    {
        const QString seguidas(10 * 1024 * 1024, QLatin1Char('a'));
        fuera.append(Banco::medir(
            modulo, QStringLiteral("mirar 10 MB de un solo caracter"),
            [seguidas] { (void)patrones->queReconoce(seguidas); }, 1,
            // El mismo limite que los 100 KB de prosa: si esto cuesta mucho mas
            // que aquello, es que hay un patron que se dispara.
            5.0));
    }

    // ── y cuanto cuesta la politica de un cliente ──────────────────
    //
    // **Esta es la cifra que no existia.** Lo de arriba mide los seis de serie;
    // una empresa anade los suyos por politica, y con quince patrones propios el
    // numero se multiplica sin que nadie lo haya mirado.
    //
    // Es lo que hay que poder ensenarle a un cliente que pregunte cuanto le
    // cuesta su politica de DLP.
    {
        QString prosa;
        prosa.reserve(1024 * 1024);
        while (prosa.size() < 1024 * 1024)
            prosa += QStringLiteral("el informe de mayo, revisado y aprobado. ");

        for (int cuantos : {1, 5, 15, 30}) {
            QStringList declarados;
            for (int n = 0; n < cuantos; ++n)
                declarados.append(
                    QStringLiteral("dni%1=[A-Z]{%2}[0-9]{6,9}[A-Z]")
                        .arg(n)
                        .arg(1 + n % 3));

            auto* suyos = new PatronesReservados;
            QList<PatronReservado> lista = PatronesReservados::losDeSerie();
            lista += PatronesReservados::losDeLaPolitica(
                declarados.join(QLatin1Char(';')));
            suyos->establecerPatrones(lista);
            suyos->establecerEncendido(true);

            fuera.append(Banco::medir(
                modulo,
                QStringLiteral("1 MB con %1 patrones de politica").arg(cuantos),
                [suyos, prosa] { (void)suyos->queReconoce(prosa); }, 5));
        }
    }

    return fuera;
}

// ── el generador, que es de lo que depende todo lo demás ────────────────────

QList<Medicion> elModuloDelGenerador() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("generador");

    // **Cuánto se parece al disco de verdad.** Esta es la cifra que dice si el
    // banco sirve: si el disco de mentira no se parece, todo lo de arriba mide
    // otra cosa.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("parecido con un disco de verdad"),
        QStringLiteral("%"),
        [] {
            const QList<Entrada> disco = pruebas::generarDisco(120000);
            return pruebas::cuantoSeParecen(pruebas::formaDe(disco),
                                            pruebas::formaDeUnDiscoDeVerdad())
                   * 100.0;
        },
        1));

    for (int cuantas : {100000, 400000}) {
        fuera.append(Banco::medirCifra(
            modulo, QStringLiteral("generar %1 rutas").arg(cuantas),
            QStringLiteral("ms"),
            [cuantas] {
                QElapsedTimer reloj;
                reloj.start();
                const QList<Entrada> x = pruebas::generarDisco(cuantas);
                (void)x.size();
                return double(reloj.nsecsElapsed()) / 1e6;
            },
            3));
    }
    return fuera;
}

// ── y aquí es donde entran solos ────────────────────────────────────────────
//
// Un objeto global que se construye antes de `main` y registra lo suyo. Es la
// única forma de que añadir un módulo no obligue a tocar ningún otro archivo.
struct SeApuntanSolos {
    SeApuntanSolos() {
        Banco::registrar(QStringLiteral("generador"), elModuloDelGenerador);
        Banco::registrar(QStringLiteral("indice"), elModuloDelIndice);
        Banco::registrar(QStringLiteral("busqueda"), elModuloDeLaBusqueda);
        Banco::registrar(QStringLiteral("contenido"), elModuloDelContenido);
        Banco::registrar(QStringLiteral("patrones"), elModuloDeLosPatrones);
    }
};
const SeApuntanSolos kSeApuntan;

}  // namespace
}  // namespace lemon

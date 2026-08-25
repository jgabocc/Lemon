#include "GeneradorDeRutas.h"

#include <QRandomGenerator>

#include <algorithm>

namespace pruebas {
namespace {

using lemon::Entrada;
using lemon::TipoEntrada;

// Las piezas con las que se arman las rutas.
//
// No son ocho carpetas fijas: son trozos que se combinan, como en un disco de
// verdad, donde `node_modules` aparece bajo cuarenta proyectos distintos y cada
// uno cuelga de una raíz larga que se repite decenas de miles de veces.
const char* const kRaices[] = {
    "C:\\Users\\jgabo\\AppData\\Local",
    "C:\\Users\\jgabo\\AppData\\Roaming",
    "C:\\Users\\jgabo\\OneDrive\\Documents",
    "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community",
    "D:\\desktop\\Kapisoft\\Kapisoft2.1",
    "D:\\RespaldoWindows\\KAPIEXPRESS\\kapi",
    "D:\\Proyectos\\atsol",
    "D:\\Respaldos\\2026\\agosto",
};

// Nombres de carpeta de los que se ven de verdad. Muchos llevan «e», que es lo
// que hace que las rutas se parezcan a las reales también por dentro.
const char* const kCarpetas[] = {
    "node_modules", "src", "dist", "build", "public", "assets", "components",
    "services", "models", "controllers", "helpers", "resources", "templates",
    "static", "media", "images", "styles", "scripts", "tests", "documents",
    "packages", "modules", "internal", "generated", "reports", "settings",
    "extensions", "cache", "profiles", "storage", "backups", "releases",
    "vendor", "lib", "bin", "obj", "Debug", "Release", "es-ES", "en-US",
    "@angular", "@types", "react-dom", "typescript", "webpack", "esm2022",
};

// Trozos con los que se arma un nombre de archivo. La proporción de «e» sale de
// aquí, y es lo que hay que acertar: el 71 % de los nombres de un disco real
// llevan una.
// Con «e»: veinte.
//
// La proporción no se elige a ojo. Con dos trozos por nombre, la probabilidad de
// que **ninguno** lleve «e» es el cuadrado de la fracción de trozos sin ella, y
// hay que acertar el 71 % de un disco de verdad: sin «e» tiene que ser algo más
// de la mitad de la lista. Veinte con y veinticuatro sin.
const char* const kNombres[] = {
    "index", "component", "service", "settings", "readme", "package",
    "helper", "resolve", "render", "element", "template", "reducer",
    "provider", "handler", "message", "response", "request", "session",
    "informe", "detalle",
    // Y sin «e», que son más de la mitad.
    "utils", "main", "config", "layout", "router", "toolbar", "modal",
    "factura", "garita", "plantilla", "backup", "logo", "icon", "photo",
    "img", "font", "hash", "spring", "sql", "shim", "polyfill", "vendor",
    "chunk", "manifest",
};

// Repartidas como en el disco de verdad: `js` es la más común con diferencia,
// y hay una cola larga.
struct ConCuanta {
    const char* ext;
    int peso;
};
const ConCuanta kExtensiones[] = {
    {"js", 780}, {"py", 360}, {"pyc", 330}, {"ts", 274}, {"png", 252},
    {"h", 243},  {"dll", 231}, {"map", 216}, {"md", 200}, {"json", 181},
    {"xml", 171}, {"txt", 127}, {"pyi", 108}, {"bin", 82}, {"gz", 75},
    {"cs", 70},  {"jpg", 60}, {"pdf", 45}, {"css", 40}, {"html", 35},
    {"sql", 30}, {"exe", 25}, {"zip", 20}, {"svg", 18}, {"lock", 12},
};

int pesoTotalDeExtensiones() {
    int t = 0;
    for (const ConCuanta& c : kExtensiones) t += c.peso;
    return t;
}

template <typename T, size_t N>
const T& unoDe(const T (&v)[N], QRandomGenerator& azar) {
    return v[azar.bounded(quint32(N))];
}

}  // namespace

Forma formaDeUnDiscoDeVerdad() {
    // Medido el 22/08/2026 sobre el índice de un equipo de trabajo, 667 627
    // entradas. Está en `PROGRESS.md` con el resto.
    Forma f;
    f.largoDeRuta = 103.7;
    f.profundidad = 9.1;
    f.largoDeNombre = 20.4;
    f.archivosPorCarpeta = 6.9;
    f.conUnaE = 0.71;
    f.carpetas = 96564;
    f.extensiones = 1263;
    return f;
}

Forma formaDe(const QList<Entrada>& entradas) {
    Forma f;
    if (entradas.isEmpty()) return f;

    qint64 sumaRuta = 0, sumaHondo = 0, sumaNombre = 0, conE = 0;
    QSet<QString> carpetas, extensiones;
    int archivos = 0;

    for (const Entrada& e : entradas) {
        sumaRuta += e.ruta.size();
        sumaHondo += e.ruta.count(QLatin1Char('\\'));
        sumaNombre += e.nombre.size();
        if (e.nombre.contains(QLatin1Char('e'), Qt::CaseInsensitive)) ++conE;
        if (e.tipo == TipoEntrada::Carpeta) {
            carpetas.insert(e.ruta);
        } else {
            ++archivos;
            carpetas.insert(e.ruta.left(e.ruta.lastIndexOf(QLatin1Char('\\'))));
            if (!e.extension.isEmpty()) extensiones.insert(e.extension);
        }
    }

    const double n = double(entradas.size());
    f.largoDeRuta = sumaRuta / n;
    f.profundidad = sumaHondo / n;
    f.largoDeNombre = sumaNombre / n;
    f.conUnaE = conE / n;
    f.carpetas = carpetas.size();
    f.extensiones = extensiones.size();
    f.archivosPorCarpeta =
        carpetas.isEmpty() ? 0 : double(archivos) / double(carpetas.size());
    return f;
}

double cuantoSeParecen(const Forma& a, const Forma& b) {
    // Campo a campo, y se toma **lo peor**: parecerse en cuatro cosas de cinco
    // no sirve si la quinta es la que decide el coste.
    const auto parecido = [](double x, double y) {
        const double mayor = qMax(qAbs(x), qAbs(y));
        if (mayor < 1e-9) return 1.0;
        return 1.0 - qAbs(x - y) / mayor;
    };

    double peor = 1.0;
    peor = qMin(peor, parecido(a.largoDeRuta, b.largoDeRuta));
    peor = qMin(peor, parecido(a.profundidad, b.profundidad));
    peor = qMin(peor, parecido(a.largoDeNombre, b.largoDeNombre));
    peor = qMin(peor, parecido(a.archivosPorCarpeta, b.archivosPorCarpeta));
    peor = qMin(peor, parecido(a.conUnaE, b.conUnaE));
    return qMax(0.0, peor);
}

QList<Entrada> generarDisco(int cuantosArchivos, quint32 semilla) {
    QRandomGenerator azar(semilla);
    QList<Entrada> fuera;
    fuera.reserve(cuantosArchivos + cuantosArchivos / 6);

    quint64 ref = 10;
    const int pesoTotal = pesoTotalDeExtensiones();

    // Se arma carpeta por carpeta, y en cada una caen unos pocos archivos: la
    // mediana real es **dos**, no seiscientos. Eso es lo que hace que el
    // diccionario de carpetas sea grande, que es parte de lo que cuesta.
    int puestos = 0;
    while (puestos < cuantosArchivos) {
        // Una raíz larga y muy repetida, y encima entre cuatro y ocho niveles.
        QString carpeta = QString::fromLatin1(unoDe(kRaices, azar));
        const int niveles = 4 + int(azar.bounded(5u));
        for (int n = 0; n < niveles; ++n) {
            carpeta += QLatin1Char('\\');
            carpeta += QString::fromLatin1(unoDe(kCarpetas, azar));
            // Cada tanto, un nivel con número: los proyectos de verdad los
            // tienen, y hacen que las rutas se parezcan sin ser iguales.
            if (azar.bounded(6u) == 0)
                carpeta += QString::number(azar.bounded(40u));
        }

        Entrada c;
        c.volumen = carpeta.left(2);
        c.ruta = carpeta;
        c.nombre = carpeta.mid(carpeta.lastIndexOf(QLatin1Char('\\')) + 1);
        c.tipo = TipoEntrada::Carpeta;
        c.ref = ref++;
        c.refPadre = 5;
        const quint64 refDeLaCarpeta = c.ref;
        fuera.append(c);

        // Cuántos archivos caen aquí. La media real es 6,9 y la mediana 2:
        // muchas carpetas con dos o tres, y unas pocas con muchísimos.
        int cuantos = 1 + int(azar.bounded(4u));
        if (azar.bounded(10u) == 0) cuantos = 20 + int(azar.bounded(80u));
        cuantos = qMin(cuantos, cuantosArchivos - puestos);

        for (int n = 0; n < cuantos; ++n) {
            // Un nombre de dos trozos, y a veces un numero detras.
            //
            // Los reales miden 20,4 caracteres de media, y acertar eso importa:
            // buscar recorre el bloque de nombres byte a byte, asi que lo que
            // se mide crece con lo que ocupan.
            QString nombre = QString::fromLatin1(unoDe(kNombres, azar));
            nombre += QLatin1Char('.');
            nombre += QString::fromLatin1(unoDe(kNombres, azar));
            if (azar.bounded(2u) == 0)
                nombre += QStringLiteral("-%1").arg(azar.bounded(100000u), 5, 10,
                                                    QLatin1Char('0'));

            // La extensión, con el reparto de un disco de verdad.
            int tirada = int(azar.bounded(quint32(pesoTotal)));
            QString ext;
            for (const ConCuanta& x : kExtensiones) {
                tirada -= x.peso;
                if (tirada < 0) {
                    ext = QString::fromLatin1(x.ext);
                    break;
                }
            }
            if (ext.isEmpty()) ext = QStringLiteral("dat");
            nombre += QLatin1Char('.') + ext;

            Entrada e;
            e.volumen = c.volumen;
            e.ruta = carpeta + QLatin1Char('\\') + nombre;
            e.nombre = nombre;
            e.extension = ext;
            e.tamano = 1024LL * (azar.bounded(4096u));
            e.tipo = TipoEntrada::Archivo;
            e.ref = ref++;
            e.refPadre = refDeLaCarpeta;
            fuera.append(e);
            ++puestos;
        }
    }
    return fuera;
}

}  // namespace pruebas

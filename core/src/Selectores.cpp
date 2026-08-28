#include "lemon/Selectores.h"

#include <QJsonArray>
#include <QStringList>

#include "lemon/Textos.h"

namespace lemon {

namespace {

// Cuantas vueltas se le dan a un `$nombre` que lleva a otro `$nombre`.
//
// Encadenar dos o tres es razonable —un selector de fila hecho con el de la
// tabla—; ocho ya no es encadenar, es un círculo. Sin tope, un nombre que se
// apunta a sí mismo cuelga el proceso de la macro, que es la peor forma de
// enterarse de una errata.
constexpr int kVueltasDeNombre = 8;

// Los prefijos explícitos de §5, y nada más.
//
// La comprobación tiene que ser **contra esta lista y por igualdad**, no «hay
// dos puntos por ahí»: los selectores CSS llevan dos puntos dentro de toda la
// vida —una pseudoclase, una posición— y quien mira solo el separador rompe la
// mitad del CSS que existe.
struct Prefijo {
    const char* texto;
    Dialecto dialecto;
};

const Prefijo kPrefijos[] = {
    {"xpath", Dialecto::XPath},
    {"css", Dialecto::Css},
    {"id", Dialecto::Id},
    {"name", Dialecto::Nombre},
    {"text", Dialecto::Texto},
    {"text*", Dialecto::TextoContiene},
    {"attr", Dialecto::Atributo},
    {"testid", Dialecto::Prueba},
    {"label", Dialecto::Etiqueta},
};

bool prefijoDe(const QString& tramo, Dialecto* fuera, QString* resto) {
    const int dosPuntos = tramo.indexOf(QLatin1Char(':'));
    if (dosPuntos <= 0) return false;
    const QString delante = tramo.left(dosPuntos);
    for (const Prefijo& p : kPrefijos) {
        if (delante.compare(QLatin1String(p.texto), Qt::CaseInsensitive) != 0) continue;
        *fuera = p.dialecto;
        *resto = tramo.mid(dosPuntos + 1).trimmed();
        return true;
    }
    return false;
}

// La detección por la forma. El orden es el de §5 y el primer carácter decide.
Dialecto porLaForma(const QString& tramo, QString* resto) {
    const QChar primero = tramo.at(0);
    if (primero == QLatin1Char('/') || primero == QLatin1Char('(')) {
        *resto = tramo;               // el XPath entero, barras incluidas
        return Dialecto::XPath;
    }
    if (primero == QLatin1Char('#')) {
        *resto = tramo.mid(1);
        return Dialecto::Id;
    }
    if (primero == QLatin1Char('.')) {
        *resto = tramo.mid(1);
        return Dialecto::Clase;
    }
    if (primero == QLatin1Char('[')) {
        *resto = tramo;               // el corchete entero: es CSS válido
        return Dialecto::Atributo;
    }
    if (primero == QLatin1Char('@')) {
        *resto = tramo.mid(1);
        return Dialecto::Prueba;
    }
    *resto = tramo;
    return Dialecto::Css;
}

// La clave que viaja en el plan. Es contrato con el otro lado, así que va en
// inglés y no cambia aunque el nombre en pantalla cambie.
const char* claveDeDialecto(Dialecto d) {
    switch (d) {
        case Dialecto::Css: return "css";
        case Dialecto::XPath: return "xpath";
        case Dialecto::Id: return "id";
        case Dialecto::Clase: return "class";
        case Dialecto::Atributo: return "attr";
        case Dialecto::Prueba: return "testid";
        case Dialecto::Nombre: return "name";
        case Dialecto::Texto: return "text";
        case Dialecto::TextoContiene: return "text_contains";
        case Dialecto::Etiqueta: return "label";
    }
    return "css";
}

}  // namespace

QString nombreDeDialecto(Dialecto d, const QString& atributoDePrueba) {
    switch (d) {
        case Dialecto::Css: return T(Txt::sel_css);
        case Dialecto::XPath: return T(Txt::sel_xpath);
        case Dialecto::Id: return T(Txt::sel_id);
        case Dialecto::Clase: return T(Txt::sel_clase);
        case Dialecto::Atributo: return T(Txt::sel_atributo);
        case Dialecto::Nombre: return T(Txt::sel_nombre);
        case Dialecto::Texto: return T(Txt::sel_texto);
        case Dialecto::TextoContiene: return T(Txt::sel_textoContiene);
        case Dialecto::Etiqueta: return T(Txt::sel_etiqueta);
        case Dialecto::Prueba:
            // No lleva nombre propio: se llama como el atributo que la suite
            // haya puesto. Quien lee el reporte necesita ver `data-qa` si eso
            // es lo que su equipo usa, no la palabra «prueba».
            break;
    }
    return atributoDePrueba;
}

Selectores::Selectores() : m_atributo(QStringLiteral("data-testid")) {}

void Selectores::establecerAtributoDePrueba(const QString& cual) {
    const QString limpio = cual.trimmed();
    if (!limpio.isEmpty()) m_atributo = limpio;
}

void Selectores::nombrar(const QString& nombre, const QString& selector) {
    const QString n = nombre.trimmed();
    if (n.isEmpty()) return;
    m_nombres.insert(n, selector);
}

void Selectores::olvidarLosNombres() { m_nombres.clear(); }

bool Selectores::hayNombre(const QString& nombre) const {
    return m_nombres.contains(nombre.trimmed());
}

QString Selectores::loQueNombra(const QString& nombre) const {
    return m_nombres.value(nombre.trimmed());
}

Selector Selectores::leer(const QString& escrito) const {
    return leer(escrito, OpcionesDeSelector());
}

Selector Selectores::leer(const QString& escrito,
                          const OpcionesDeSelector& opciones) const {
    Selector fuera = leerTramos(escrito, kVueltasDeNombre);
    fuera.comoSeEscribio = escrito.trimmed();
    fuera.atributoDePrueba = m_atributo;
    if (!fuera.vale) return fuera;

    // `within` va **delante**: acota, no se acota. Que acabe en los mismos
    // tramos que un `>>` escrito a mano es lo que hace que las dos formas de
    // escribir lo mismo signifiquen lo mismo.
    if (!opciones.dentroDe.trimmed().isEmpty()) {
        const Selector dentro = leerTramos(opciones.dentroDe, kVueltasDeNombre);
        if (!dentro.vale) {
            Selector malo;
            malo.comoSeEscribio = fuera.comoSeEscribio;
            malo.atributoDePrueba = m_atributo;
            malo.queja = dentro.queja;
            return malo;
        }
        QList<Tramo> juntos = dentro.tramos;
        juntos.append(fuera.tramos);
        fuera.tramos = juntos;
    }

    // El `nth` es del último tramo, no de la cadena: «la tercera fila» acota
    // dentro de la tabla, no elige la tercera tabla.
    if (opciones.cual > 0) fuera.cual = opciones.cual;
    return fuera;
}

Selector Selectores::leerTramos(const QString& escrito, int vueltas) const {
    Selector fuera;
    fuera.atributoDePrueba = m_atributo;
    fuera.comoSeEscribio = escrito.trimmed();

    const QString entero = escrito.trimmed();
    if (entero.isEmpty()) {
        fuera.queja = T(Txt::sel_vacio);
        return fuera;
    }
    if (vueltas <= 0) {
        fuera.queja = F(Txt::sel_enCirculo).con(QStringLiteral("texto"), entero);
        return fuera;
    }

    const QStringList trozos = entero.split(QStringLiteral(">>"));
    for (const QString& crudo : trozos) {
        const QString tramo = crudo.trimmed();
        if (tramo.isEmpty()) {
            fuera.tramos.clear();
            fuera.queja = F(Txt::sel_tramoVacio).con(QStringLiteral("texto"), entero);
            return fuera;
        }

        // Un `$nombre` no es un dialecto: es lo que la suite guardó con ese
        // nombre, que puede ser a su vez una cadena entera. Se lee y sus tramos
        // se empalman aquí, para que la cadena funcione aunque el nombre valga
        // por tres tramos.
        if (tramo.startsWith(QLatin1Char('$'))) {
            const QString nombre = tramo.mid(1).trimmed();
            if (!m_nombres.contains(nombre)) {
                fuera.tramos.clear();
                fuera.queja = F(Txt::sel_sinNombre).con(QStringLiteral("nombre"), nombre);
                return fuera;
            }
            const Selector suyo = leerTramos(m_nombres.value(nombre), vueltas - 1);
            if (!suyo.vale) {
                fuera.tramos.clear();
                fuera.queja = suyo.queja;
                return fuera;
            }
            fuera.tramos.append(suyo.tramos);
            continue;
        }

        Tramo t;
        t.comoSeEscribio = tramo;
        QString resto;
        if (prefijoDe(tramo, &t.dialecto, &resto)) {
            if (resto.isEmpty()) {
                fuera.tramos.clear();
                fuera.queja =
                    F(Txt::sel_prefijoSinNada).con(QStringLiteral("texto"), tramo);
                return fuera;
            }
        } else {
            t.dialecto = porLaForma(tramo, &resto);
            if (resto.isEmpty()) {
                fuera.tramos.clear();
                fuera.queja =
                    F(Txt::sel_prefijoSinNada).con(QStringLiteral("texto"), tramo);
                return fuera;
            }
        }
        t.valor = resto;
        fuera.tramos.append(t);
    }

    fuera.vale = !fuera.tramos.isEmpty();
    if (!fuera.vale) fuera.queja = T(Txt::sel_vacio);
    return fuera;
}

QString Selectores::comoSeLeyo(const Selector& s) {
    if (s.tramos.isEmpty()) return QString();

    QString dicho;
    for (int i = 0; i < s.tramos.size(); ++i) {
        const Tramo& t = s.tramos.at(i);
        const QString uno = F(Txt::sel_leidoComo)
                                .con(QStringLiteral("dialecto"),
                                     nombreDeDialecto(t.dialecto, s.atributoDePrueba))
                                .con(QStringLiteral("valor"), t.valor);
        dicho = i == 0 ? uno
                       : F(Txt::sel_yDentro)
                             .con(QStringLiteral("fuera"), dicho)
                             .con(QStringLiteral("dentro"), uno);
    }
    if (s.cual > 0) {
        dicho = F(Txt::sel_elNumero)
                    .con(QStringLiteral("lectura"), dicho)
                    .con(QStringLiteral("n"), s.cual);
    }
    return dicho;
}

QString Selectores::nadaEncontrado(const Selector& s) {
    return F(Txt::sel_nadaEncontrado)
        .con(QStringLiteral("texto"), s.comoSeEscribio)
        .con(QStringLiteral("lectura"), comoSeLeyo(s));
}

QString Selectores::demasiados(const Selector& s, int cuantos) {
    return F(Txt::sel_demasiados, cuantos)
        .con(QStringLiteral("texto"), s.comoSeEscribio)
        .con(QStringLiteral("lectura"), comoSeLeyo(s))
        .con(QStringLiteral("n"), cuantos);
}

QJsonObject Selectores::plan(const Selector& s) {
    QJsonArray tramos;
    for (const Tramo& t : s.tramos) {
        QJsonObject uno;
        uno.insert(QStringLiteral("how"),
                   QString::fromLatin1(claveDeDialecto(t.dialecto)));
        uno.insert(QStringLiteral("what"), t.valor);
        tramos.append(uno);
    }
    QJsonObject fuera;
    fuera.insert(QStringLiteral("hops"), tramos);
    fuera.insert(QStringLiteral("attr"), s.atributoDePrueba);
    if (s.cual > 0) fuera.insert(QStringLiteral("nth"), s.cual);
    return fuera;
}

}  // namespace lemon

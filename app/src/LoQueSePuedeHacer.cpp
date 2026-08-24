#include "LoQueSePuedeHacer.h"

#include <QFileInfo>

#include "lemon/Textos.h"

namespace lemon {
namespace {

struct Nombre {
    QueHacer que;
    const char* canonico;
};

const Nombre kNombres[] = {
    {QueHacer::Abrir, "open"},
    {QueHacer::AbrirCon, "open-with"},
    {QueHacer::VerLaCarpeta, "reveal"},
    {QueHacer::CopiarLaRuta, "copy-path"},
    {QueHacer::Favorito, "favorite"},
    {QueHacer::Copiar, "copy"},
    {QueHacer::Cortar, "cut"},
    {QueHacer::CopiarEn, "copy-to"},
    {QueHacer::MoverA, "move-to"},
    {QueHacer::PegarAqui, "paste"},
    {QueHacer::ALaPapelera, "trash"},
    {QueHacer::BorrarDelDisco, "delete"},
};

QString comoSeLee(QueHacer que, int cuantos) {
    switch (que) {
        case QueHacer::Abrir:          return T(Txt::detalle_abrir);
        case QueHacer::AbrirCon:       return T(Txt::detalle_abrirCon);
        case QueHacer::VerLaCarpeta:   return T(Txt::detalle_verCarpeta);
        case QueHacer::CopiarLaRuta:   return T(Txt::detalle_copiarRuta);
        case QueHacer::Favorito:       return T(Txt::detalle_favorito);
        case QueHacer::Copiar:         return T(Txt::menu_copiar);
        case QueHacer::Cortar:         return T(Txt::menu_cortar);
        // **El texto dice cuántos.** «Mover 12 elementos a…» es lo que hace que
        // nadie mueva doce creyendo que mueve uno.
        case QueHacer::CopiarEn:
            return cuantos > 1 ? F(Txt::menu_copiarVariosEn, cuantos)
                                     .con(QStringLiteral("n"), cuantos)
                               : T(Txt::menu_copiarEn);
        case QueHacer::MoverA:
            return cuantos > 1 ? F(Txt::menu_moverVariosA, cuantos)
                                     .con(QStringLiteral("n"), cuantos)
                               : T(Txt::menu_moverA);
        case QueHacer::PegarAqui:      return T(Txt::menu_pegarAqui);
        case QueHacer::ALaPapelera:    return T(Txt::detalle_aLaPapelera);
        case QueHacer::BorrarDelDisco: return T(Txt::detalle_eliminar);
    }
    return {};
}

}  // namespace

QString LoQueSePuedeHacer::nombreDe(QueHacer que) {
    for (const Nombre& n : kNombres)
        if (n.que == que) return QString::fromLatin1(n.canonico);
    return {};
}

bool LoQueSePuedeHacer::desdeNombre(const QString& nombre, QueHacer* fuera) {
    for (const Nombre& n : kNombres) {
        if (nombre.compare(QLatin1String(n.canonico), Qt::CaseInsensitive) != 0)
            continue;
        if (fuera) *fuera = n.que;
        return true;
    }
    return false;
}

QList<Accion> LoQueSePuedeHacer::con(const Resultado& r, int cuantos,
                                     bool hayAlgoParaPegar) {
    QList<Accion> fuera;
    const auto meter = [&](QueHacer que, bool destructiva = false,
                           bool abreGrupo = false) {
        Accion a;
        a.que = que;
        a.comoSeLee = comoSeLee(que, cuantos);
        a.nombre = nombreDe(que);
        a.esDestructiva = destructiva;
        a.abreGrupo = abreGrupo;
        fuera.append(a);
    };

    // Lo que no está en el disco —una cuenta, algo que copiaste, un destino, una
    // tabla— no tiene acciones de archivo. Enseñarlas y que no hagan nada es
    // peor que no enseñarlas.
    const QString ruta = r.ruta();
    const bool esDelDisco = !r.esCuenta() && !r.esActividad() && !r.esCopiado()
                            && !r.esDestino() && !r.esTabla()
                            && !r.esHerramienta() && !ruta.isEmpty();
    if (!esDelDisco) {
        meter(QueHacer::Abrir);
        return fuera;
    }

    const QFileInfo info(ruta);
    const bool esCarpeta = info.isDir();

    meter(QueHacer::Abrir);
    // Una carpeta no se abre «con» otro programa: se abre, y punto.
    if (!esCarpeta && cuantos == 1) meter(QueHacer::AbrirCon);
    // Con varias marcadas, «ver la carpeta que lo contiene» no sabe cuál.
    if (cuantos == 1) meter(QueHacer::VerLaCarpeta);
    meter(QueHacer::CopiarLaRuta);
    if (cuantos == 1) meter(QueHacer::Favorito);

    meter(QueHacer::Copiar, false, /*abreGrupo=*/true);
    meter(QueHacer::Cortar);
    meter(QueHacer::CopiarEn);
    meter(QueHacer::MoverA);
    // Pegar solo tiene sentido dentro de una carpeta, y solo si hay algo que
    // pegar. Una acción que no puede hacer nada no se enseña.
    if (esCarpeta && hayAlgoParaPegar) meter(QueHacer::PegarAqui);

    meter(QueHacer::ALaPapelera, /*destructiva=*/true, /*abreGrupo=*/true);
    meter(QueHacer::BorrarDelDisco, /*destructiva=*/true);
    return fuera;
}

}  // namespace lemon

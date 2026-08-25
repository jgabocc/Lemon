// El banco de pruebas, por motor.
//
// **Esta pieza no optimiza nada**: es el instrumento con el que se va a medir.
// Ninguno de los fallos de rendimiento de este proyecto se encontró leyendo
// código —todos salieron midiendo— y uno salió al revés: el generador sintético
// decía 15,49 ms donde el disco real daba 30, así que la curva mentía hacia
// abajo y el margen calculado era falso por construcción.
//
// Un banco que miente es peor que no tenerlo: da permiso para optimizar lo que
// no duele.
//
// ── un módulo, un banco ─────────────────────────────────────────────────────
//
// Separado por motor, que es lo que permite mirar uno sin el ruido de los demás.
// **Un módulo nuevo entra solo**: se registra desde su propio archivo y aparece
// en la lista sin que nadie venga a tocar esto.
//
// ── tiempo, CPU y memoria, las tres ─────────────────────────────────────────
//
// Hasta ahora solo se medía tiempo, y eso escondió durante fases enteras que el
// vigilante gastaba un núcleo completo mirándose escribir. Un motor que va
// rápido quemando un núcleo no va rápido: va rápido a costa del resto del
// equipo.
//
// **Mediana y peor caso, nunca la media.** La media escondió dos cosas en la
// prueba del disco: una muestra mala rozando el límite, y una regresión de una
// de cada cinco que se diluía. Y **cuántas muestras** salió cada cifra: un
// número sin eso no se puede comparar con el de la semana que viene.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The benchmark, per engine.
//
// **This piece optimises nothing**: it is the instrument the measuring will be
// done with. None of this project's performance bugs was found by reading code
// —all of them came out of measuring— and one came out backwards: the synthetic
// generator said 15.49 ms where the real disk gave 30.
//
// A benchmark that lies is worse than no benchmark: it gives permission to
// optimise what does not hurt.
//
// Time, CPU and memory, all three. **Median and worst case, never the mean**,
// and how many samples each figure came from.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace lemon {

// Lo que sale de medir una cosa.
struct Medicion {
    QString modulo;      // "busqueda"
    QString que;         // "buscar una letra sobre 700 000"
    QString unidad = QStringLiteral("ms");

    double mediana = 0;
    double peor = 0;
    int muestras = 0;

    // **Del proceso que hace el trabajo, no del sistema.** Con Lemon repartido
    // en procesos —indexador, puente, macro, http, sql— esto solo tiene sentido
    // por proceso.
    double cpuMs = 0;
    // Pico, no final: lo que hay que saber es cuánto llegó a pedir.
    double picoMB = 0;

    // Lo que promete el producto, si lo promete. Cero cuando no hay límite
    // escrito y esto es solo una cifra que vigilar.
    double limite = 0;

    // ¿Está rozando su límite? A partir del 80 % sube arriba del informe: eso es
    // lo que convierte una tabla en una lista de por dónde empezar.
    bool rozando() const {
        return limite > 0 && mediana >= limite * 0.80;
    }
    bool pasado() const { return limite > 0 && mediana > limite; }

    QJsonObject aJson() const;
    static Medicion desdeJson(const QJsonObject& o);
};

// Cómo estaba el equipo mientras se medía. Tres de los cuatro fallos previos
// eran ruido de fondo y se perdieron horas decidiendo si eran reales.
struct ComoEstabaElEquipo {
    double cpuDeFondo = 0;   // 0 a 1
    int nucleos = 0;
    bool cargado() const { return cpuDeFondo > 0.25; }

    QJsonObject aJson() const;
    static ComoEstabaElEquipo desdeJson(const QJsonObject& o);
};

struct Vuelta {
    QString cuando;
    QString equipo;
    QString version;
    ComoEstabaElEquipo comoEstaba;
    QList<Medicion> mediciones;
    // Qué se reinició entre módulos. El informe lo dice, con la lección de T1
    // delante: el reset existía y no bastaba.
    QStringList loQueSeReinicia;

    QJsonObject aJson() const;
    static Vuelta desdeJson(const QJsonObject& o);
};

class Banco {
public:
    // Lo que hace un módulo cuando le toca. Devuelve sus mediciones.
    using Modulo = std::function<QList<Medicion>()>;

    // **Registrar es todo lo que hace falta.** Un módulo nuevo aparece solo.
    static void registrar(const QString& modulo, Modulo como);
    static QStringList modulos();

    // Correr uno, o todos si va vacío.
    static Vuelta correr(const QString& modulo = QString());

    // ── medir una cosa ──────────────────────────────────────────────────
    //
    // Calienta antes —y **descarta lo caliente**: la caché fría y la caliente
    // son dos cosas distintas, las dos interesan, y mezcladas no dicen nada— y
    // luego toma `cuantas` muestras.
    static Medicion medir(const QString& modulo, const QString& que,
                          const std::function<void()>& hacerlo,
                          int cuantas = 9, double limite = 0);

    // Lo mismo cuando lo que se mide no es tiempo: la función devuelve el
    // número y aquí solo se resumen las muestras.
    static Medicion medirCifra(const QString& modulo, const QString& que,
                               const QString& unidad,
                               const std::function<double()>& cuanto,
                               int cuantas = 5, double limite = 0);

    // Cuánto ruido hay ahora mismo. Se mira **antes** de empezar y se apunta.
    static ComoEstabaElEquipo mirarElEquipo();

    // Y para las pruebas del propio banco: meter una lentitud a propósito.
    // Un banco que nunca se ha visto detectar una regresión no ha demostrado que
    // detecte regresiones.
    static void ponerUnaLentitud(int ms);
    static int laLentitud();
};

}  // namespace lemon

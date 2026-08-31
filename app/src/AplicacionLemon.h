// Junta las piezas: preferencias, tema, atajo global, bandeja, ventana,
// índice y buscador. Lemon vive aquí aunque no haya ninguna ventana abierta.
#pragma once

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>

#include "lemon/Ajustes.h"
#include "lemon/Buscador.h"
#include "lemon/Escaner.h"
#include "lemon/Destinos.h"
#include "lemon/Indice.h"
#include "lemon/Flujo.h"
#include "lemon/Ordenes.h"
#include "lemon/Portapapeles.h"
#include "lemon/PuentePowerShell.h"
#include "lemon/Vigilante.h"
#include "lemon/Theme.h"
#include "LoQueSePuedeHacer.h"
#include "lemon/plataforma/AtajoGlobal.h"
#include "lemon/plataforma/TemaSistema.h"
#include "lemon/plataforma/Volumenes.h"
#include "PuenteDeMacro.h"
#include "Guardadas.h"
#include "Permisos.h"

class QProcess;
class QThread;
class QTimer;

namespace lemon {

class AnfitrionDeMacro;
class PuenteRemoto;
class Bienvenida;
class VigilanteDelPortapapeles;
class Recorte;

class IconoBandeja;
class ServidorOrdenes;
class Miniaturas;
class ProveedorIconos;
class VentanaLemon;
enum class Pestana;

class AplicacionLemon : public QObject {
    Q_OBJECT

public:
    // Qué contestar sin enseñar la pantalla. **Solo en modo de prueba.**
    //
    // La pantalla es un diálogo modal, y un diálogo modal para el bucle de
    // eventos: `lemon test` se quedaría esperando un clic que nadie va a dar.
    // Con esto un caso dice de antemano qué va a contestar, y así se puede
    // probar **lo que importa**: que sin permiso el verbo rebota.
    //
    // De fábrica es `Preguntar`, o sea que fuera de las pruebas no cambia nada.
    enum class QueContestar { Preguntar, Conceder, Negar };
    void contestarLosPermisosSinPreguntar(QueContestar que);

    explicit AplicacionLemon(QObject* padre = nullptr);
    ~AplicacionLemon() override;

    // Arranca: lee las preferencias, pinta la bandeja y toma el atajo.
    // Devuelve false solo si el sistema no ofrece bandeja, que es el único
    // caso en que Lemon no tiene dónde vivir.
    bool arrancar();

    Ajustes& ajustes() { return m_ajustes; }
    Indice& indice() { return m_indice; }
    Destinos& destinos() { return m_destinos; }
    Buscador& buscador() { return *m_buscador; }
    VentanaLemon* ventana() { return m_ventana.get(); }
    const Tema& tema() const { return m_tema; }

    // Vuelve a tomar el atajo que digan las preferencias y avisa si no pudo.
    void registrarAtajo();

    // Rehace el índice desde cero, en segundo plano.
    void revisarElIndice();

    // ── la otra puerta ──────────────────────────────────────────────────
    //
    // Lo que llega por la consola se atiende con las mismas piezas que usa la
    // ventana. Es la misma Lemon, pedida de otra forma.
    Respuesta atenderOrden(const Peticion& orden);

private slots:
    void alCambiarAjuste(const QString& clave, const QVariant& valor);

    // ── la sesión de comandos ───────────────────────────────────────────
    void alPedirComando(const QString& texto);
    void alSalirDeLaSesion();
    void alPedirComandoAnterior(int haciaAtras);
    void alEscribir(const QString& texto);
    void alCambiarPestana(lemon::Pestana p);
    // ── el menú del clic derecho ──────────────────────────────
    //
    // Lo que se puede hacer sale de `LoQueSePuedeHacer`, que es la misma lista
    // que usa el panel de detalles. Aquí solo se hace lo que se eligió.
    void ensenarElMenuDeAcciones(const QPoint& donde);
    void hacerLoDelMenu(QueHacer que);
    // Adónde llevar lo señalado. **Se elige con Lemon**, escribiendo: es lo que
    // Lemon sabe hacer mejor que nadie, y evita el último diálogo nativo que
    // quedaría.
    QString aQueCarpetaLoLlevo(const QString& pregunta);
    QStringList loQueEstaSenalado() const;

    void alAbrir(const lemon::Resultado& r);
    void alAlternarFavorito(const lemon::Resultado& r);
    void alAvanzarElEscaneo(lemon::ProgresoEscaneo estado);
    void alTerminarElEscaneo();
    void alHaberCambios(lemon::ResumenDeCambios resumen);
    void alHacerFaltaRehacer(const QString& volumen);

private:
    void recalcularTema();
    void abrirElIndice();
    void lanzarElEscaneo(bool desdeCero);
    void arrancarElVigilante();
    void aplicarLoGuardado();
    void arrancarElLectorDeContenido();
    // Lanza la búsqueda dentro de los archivos aparte de la ventana.
    void buscarElContenidoAparte(const QString& texto);

    Respuesta atenderBusqueda(const Peticion& orden);
    Respuesta atenderAccion(const Peticion& orden);
    Respuesta atenderAsociaciones(const Peticion& orden);
    Respuesta atenderFavoritos(const Peticion& orden);
    Respuesta atenderDestinos(const Peticion& orden);
    // Probar la interfaz: `test` corre casos enteros, `ui` da un paso.
    Respuesta atenderPruebas(const Peticion& orden);
    Respuesta atenderUnPaso(const Peticion& orden);
    // Al acabar un caso, el estado vuelve a como estaba: sin texto, sin
    // seleccion, pestana Todo. El siguiente caso no puede heredar nada.
    void dejarLaVentanaComoEstaba();
    // Mete los archivos de una carpeta en el indice. Solo en modo de prueba.
    bool sembrarParaPruebas(const QString& carpeta, QString* porque);
    Respuesta atenderIndice(const Peticion& orden);
    Respuesta atenderPortapapeles(const Peticion& orden);
    Respuesta atenderComandos(const Peticion& orden);
    Respuesta atenderMacros(const Peticion& orden);
    Respuesta atenderFlujos(const Peticion& orden);
    // Un paso de un flujo, por la puerta que le toca. Lo llama el
    // ejecutor, que no tiene manos.
    bool hacerUnPasoDelFlujo(const PasoDelFlujo& paso, LoQueDioUnPaso* dio,
                             QString* porque, QString* resumen);
    // El registro de la empresa: verlo, sacarlo o borrar lo de alguien.
    Respuesta atenderRegistro(const Peticion& orden);
    Respuesta atenderConfiguracion(const Peticion& orden);
    Respuesta atenderRevision(const Peticion& orden);
    // De «#3» a la ruta que ocupaba ese sitio en la última búsqueda.
    QString rutaDeLoPedido(const QString& queDijo, QString* errorFuera) const;
    // El prefijo de los comandos, tal como esté configurado.
    QString prefijoDeComandos() const;
    // ¿Lo escrito empieza por el prefijo? Devuelve lo que va después.
    bool esUnComando(const QString& texto, QString* comandoFuera = nullptr) const;
    void asegurarElPuente();
    // Levanta y estrena la sesion de comandos mientras se termina de escribir.
    void prepararElPuente();
    void lanzarElComando(const QString& comando);
    void pararElLectorDeContenido();

    // Los destinos: se rehacen cuando cambian las aplicaciones instaladas o
    // cuando el usuario añade o quita uno.
    void rehacerLosDestinos();
    QString comoSeLlama(const Destino& destino) const;
    // Abre un resultado en el destino que se diga; vacío, con lo que Windows
    // tenga. Apunta el uso y la actividad.
    bool abrirEnElDestino(const Resultado& r, const QString& idDestino);

    // El selector: se entra con Ctrl+Enter sobre algo de la lista, y lo que se
    // escriba a partir de ahí filtra destinos en vez de buscar en el equipo.
    void abrirElSelectorDeDestinos(const QList<Resultado>& cuales);
    void mostrarLosDestinos();
    void salirDelSelectorDeDestinos();
    void alElegirDestino(const Destino& destino, bool siempre);

    // De qué se está eligiendo destino. Vacío fuera del selector.
    //
    // Es una lista porque se pueden marcar varias cosas y mandarlas todas al
    // mismo sitio. El orden de los destinos se calcula con la primera: si son
    // de tipos distintos, no hay una regla que valga para todas.
    QList<Resultado> m_paraAbrir;
    bool estoyEligiendoDestino() const;

    // Vuelve a llamar al lector porque hay archivos que releer, pero no ahora
    // mismo: guardar un archivo en un editor genera varios cambios seguidos, y
    // un proyecto compilando genera cientos. Se espera a que amaine.
    void releerLoQueCambioDentroDeUnRato();
    // `sinPerderLoElegido` cuando la lista se rehace sola —porque llegó lo que
    // dicen los archivos por dentro, o porque algo cambió en el disco— y no
    // porque el usuario haya escrito.
    void volverABuscar(bool sinPerderLoElegido = false);
    void decirEnLaVentana(const QString& texto);
    bool hayQueDarLaBienvenida() const;
    void rehacerLaCopiaEnOtroHilo();
    void quizaDarLaBienvenida();

    // ── el portapapeles ─────────────────────────────────────────────────
    void abrirElPortapapeles();
    void recortarLaPantalla();
    void mostrarElPortapapeles();
    void pegarLoElegido(const Resultado& r);
    void fijarLoElegido();
    void editarLoElegido();
    void quitarLoElegido();
    bool estoyEnElPortapapeles() const;

    Ajustes m_ajustes;
    Tema m_tema = Tema::oscuro();

    Indice m_indice;
    // Dónde se abre cada cosa. Se rehace cuando cambian las aplicaciones.
    Destinos m_destinos;
    std::unique_ptr<Volumenes> m_volumenes;
    std::unique_ptr<Buscador> m_buscador;
    std::unique_ptr<ProveedorIconos> m_iconos;
    std::unique_ptr<Miniaturas> m_miniaturas;

    // El escaneo corre en su propio hilo: leer un disco entero no puede
    // congelar la ventana.
    QThread* m_hiloEscaneo = nullptr;
    Escaner* m_escaner = nullptr;
    bool m_escaneando = false;
    bool m_relecturaPedida = false;
    ProgresoEscaneo m_ultimoProgreso;
    // **La primera vez y solo la primera.** Cierto mientras se hace la lista
    // del equipo sin tener nada en el indice; se apaga en cuanto los nombres
    // estan todos. Mientras esta, no se busca: media lista contesta mal.
    bool m_primeraVez = false;

    // El diario de cambios se lee en su propio hilo: mirar dos discos cada
    // cuarto de segundo no puede notarse en la ventana.
    // El vigilante trabaja sobre su propia conexión: ver arrancarElVigilante.
    std::unique_ptr<Indice> m_indiceVigilante;

    // Buscar dentro de los archivos: su propia conexión y su propio hilo, para
    // que teclear no espere nunca por ello. Se guarda lo último que se buscó y
    // lo que salió, y solo se usa si sigue valiendo para lo que hay escrito.
    std::unique_ptr<Indice> m_indiceContenido;
    QFutureWatcher<QStringList>* m_vigiaDelContenido = nullptr;

    // Rehacer la copia en memoria del buscador, en otro hilo.
    //
    // Cuesta segundos con un índice grande y se rehace a menudo; hacerlo en
    // este hilo era lo que dejaba a Lemon sin aparecer al pulsar el atajo justo
    // después de instalarlo.
    QFutureWatcher<void>* m_vigiaDeLaCopia = nullptr;
    std::unique_ptr<Indice> m_indiceDeLaCopia;   // su propia conexión
    std::unique_ptr<Buscador> m_copiaReciente;
    bool m_rehaciendoLaCopia = false;
    bool m_hayQueRehacerlaOtraVez = false;
    QString m_textoDelContenido;
    QStringList m_rutasDelContenido;
    QString m_contenidoEnMarcha;
    QThread* m_hiloVigilante = nullptr;
    Vigilante* m_vigilante = nullptr;
    // El que lee lo que dicen los archivos por dentro. Proceso aparte: ese
    // trabajo no puede pasar dentro de la ventana.
    QProcess* m_indexador = nullptr;
    // Cuántos archivos le faltaban por leer la última vez que dijo algo.
    int m_faltaPorLeer = 0;

    std::unique_ptr<PuentePowerShell> m_puente;

    // El proceso donde corre una macro. Se monta la primera vez que hace
    // falta: quien no use macros no paga por ellas.
    std::unique_ptr<PuenteDeMacro> m_macro;
    // Lo que se le concedió a la macro que está corriendo. Vacío entre una y
    // otra: una macro no hereda lo de la anterior.
    QSet<Permiso> m_permisosDeLaMacro;
    // Y a qué sitios puede ir, si declaró `net`. Sin lista, a ninguno.
    QStringList m_dominiosDeLaMacro;
    // Y a que bases. **Sin lista, ninguna**: es la misma regla que los
    // dominios, y por lo mismo.
    QStringList m_conexionesDeLaMacro;
    QueContestar m_queContestar = QueContestar::Preguntar;
    void asegurarElProcesoDeMacro();

public:
    // ¿Hay una macro en marcha? Es lo que mira Escape antes de cerrar nada.
    bool hayMacroCorriendo() const;
    // Corta la macro que esté corriendo. Devuelve si había alguna.
    bool cortarLaMacro();

    // Lo que una macro pide, hecho aquí. **El intérprete pide; Lemon hace**
    // (`MACROS.md` §4). Vive en `VerbosDeMacro.cpp`.
    // El anfitrión, montado la primera vez que hace falta. Los verbos viven
    // ahí y no aquí: eso es lo que deja que la consola los atienda sin ventana.
    AnfitrionDeMacro& anfitrionDeMacros() const;
    mutable std::unique_ptr<AnfitrionDeMacro> m_anfitrion;

    // `lemon.run`: la salida a Windows, por el puente que ya existe.
    // El comando que una macro tiene lanzado, si hay alguno. Es lo que Escape
    // tiene que cancelar antes de matar la macro: si no, se queda corriendo en
    // Windows sin nadie que lo pare.
    qint64 m_comandoDeLaMacro = 0;

    // Lo que una macro le pregunta a una base, por la misma puerta que la
    // consola: `lemon db`. Ahi dentro estan las reglas de escritura, la
    // conexion de por defecto y el registro.
    // Lo que trae una consulta, en la lista. Con la ventana cerrada no hace
    // nada: la consola ya contesta con su texto.
    void ensenarLoDeLaBase(const Peticion& orden, const Respuesta& r);
    // Lo que contesto una peticion, en la lista. Y la pregunta de antes de
    // disparar algo que cambia cosas.
    void ensenarLoDeLaApi(const Peticion& orden, const Respuesta& r);
    bool preguntarAntesDeDisparar(const QString& resumen);
    bool preguntarALaBaseDesdeLaMacro(const QJsonObject& que, QJsonObject* resultado,
                                      QString* porque);
    bool correrDesdeLaMacro(const QString& comando, QJsonObject* resultado,
                            QString* porque);

    bool atenderVerboDeMacro(const QString& verbo, const QJsonObject& args,
                             QJsonValue* valor, QString* porque);
    // Las macros marcadas con la estrella, en su propio grupo.
    //
    // Solo las marcadas: escribir «ordenar» tiene que seguir devolviendo
    // archivos, y algo que **hace** cosas solo sale ahí si tú lo pusiste
    // (`MACROS.md` §8).
    // Los prefijos de la barra: `/` macros, `@` peticiones.
    enum class Prefijo { Ninguno, Macro, Api, Base, Flujo };
    // Lo que se escribe detras de `#`: una consulta contra la conexion de
    // siempre. Se ensena, no se lanza.
    void meterLaConsulta(Resultados* r, const QString& sql) const;
    Prefijo queSePidio(const QString& texto, QString* restoFuera) const;

    // Los flujos guardados, al escribir `&`. Como las peticiones: **solo el
    // nombre y cuantos pasos**, que lo que hace cada paso vive en la
    // configuracion y una lista de resultados se ve de lejos.
    void meterLosFlujos(Resultados* r, const QString& texto) const;

    void meterLasPeticiones(Resultados* r, const QString& texto,
                            bool loPidioUnPrefijo = false) const;
    void meterLasMacrosMarcadas(Resultados* r, const QString& texto,
                                bool loPidioUnPrefijo = false) const;
    // Las tablas de las bases configuradas, del esquema guardado. No se le
    // pregunta a la base en cada tecla: seria una conexion por letra.
    void meterLasTablas(Resultados* r, const QString& texto) const;
    // Marca lo que vino de un recurso de red que ahora no contesta.
    void marcarLoQueNoContesta(Resultados* r) const;
    // Cuánto tardó la última búsqueda. Es la promesa de `Lemon.md` §4 —escribir
    // se siente instantáneo— y sin poder mirarla desde un caso, un caso de
    // rendimiento solo puede comprobar que la fila salió, no que salió rápido.
    qint64 m_msDeLaUltimaBusqueda = 0;
    // Cuantas busquedas van, y cual fue la ultima que miro `search-under`.
    // Sin esto, un caso que comprueba el tope **sin haber buscado** sale verde
    // mirando el numero del caso anterior, o el cero de fabrica: verde midiendo
    // la envoltura, que es el fallo que se repite.
    qint64 m_cuantasBusquedas = 0;
    qint64 m_ultimaBusquedaMirada = -1;
    QString m_consultaDeLaUltimaBusqueda;
    // Escape puesto mientras una consulta corre. Lo lee el puente, que se
    // lo dice al proceso, que **la mata en el servidor**: una consulta viva
    // al otro lado sigue comiendose la CPU y con sus bloqueos puestos
    // mientras quien la lanzo cree que la paro.
    bool m_cortarLaConsulta = false;

public:
    qint64 msDeLaUltimaBusqueda() const { return m_msDeLaUltimaBusqueda; }
    qint64 cuantasBusquedas() const { return m_cuantasBusquedas; }
    QString consultaDeLaUltimaBusqueda() const {
        return m_consultaDeLaUltimaBusqueda;
    }

private:
    // Los patrones que no deben entrar al portapapeles (fase D2).
    void aplicarLosPatronesDelPortapapeles();
    // El motor de las unidades de red, si hay carpetas que mirar.
    std::unique_ptr<PuenteRemoto> m_remoto;
    void arrancarElMotorRemoto();
    // Ejecutar una macro desde la lista, con su confirmación si hace falta.
    void alAbrirUnaMacro(const MacroEnLaLista& cual);

    // La regla 5: una macro no alcanza lo que el índice no alcanza.
    bool laMacroNoLlegaAhi(const QString& ruta, QString* porque) const;

    // ── los permisos (2.3) ────────────────────────────────────
    //
    // **Se comprueban aquí, nunca en el intérprete** (`MACROS.md` §4). El
    // proceso de la macro no tiene con qué hacer daño aunque alguien se escape
    // de él, y eso solo es cierto si quien decide está de este lado.
    void establecerPermisosDeLaMacro(const QSet<Permiso>& cuales);
    // Pide lo que falte, si hace falta preguntar. Devuelve false si no se
    // concedió: entonces la macro no arranca.
    // `comoSeLlama` es lo que se le enseña a quien concede. Lo que se guarda
    // sigue siendo la huella de la fuente: cambiar la macro tiene que volver a
    // preguntar. Pero **preguntar por una huella no es preguntar**: nadie sabe
    // si concederle el portapapeles a «6dffdc67ece8abba» es buena idea.
    bool asegurarLosPermisos(const QString& fuente, QString* porque,
                             const QString& comoSeLlama = QString());
    QSet<Permiso> permisosConcedidos() const { return m_permisosDeLaMacro; }
    // La pantalla que los concede. Devuelve si se concedieron.
    bool preguntarPorLosPermisos(const QString& cual,
                                 const QSet<Permiso>& cuales);

signals:
    // El progreso de una macro, a la barra que ya existe. No se dibuja nada
    // nuevo: es el mismo camino que las barras de la fase 9.
    void avanceDeMacro(int hechos, int total, const QString& que);

private:
    // `ask` y `pick_file`. Devuelve false si no hubo respuesta -se cerró el
    // diálogo, o no había ventana-, y entonces la macro recibe `nil`.
    bool preguntarDesdeLaMacro(const QString& verbo, const QJsonObject& args,
                               QString* elegido);

    // Por dónde va el usuario recorriendo el historial con las flechas.
    int m_dondeDelHistorial = -1;
    QString m_loQueEstabaEscribiendo;
    // La primera palabra del comando en curso, para reconocer su progreso.
    QString m_herramientaEnCurso;

    // Lo último que devolvió «lemon search», para que «lemon open #3» sepa de
    // qué está hablando.
    QList<Resultado> m_ultimaBusqueda;
    std::unique_ptr<ServidorOrdenes> m_servidor;
    // La bienvenida de la primera vez. Nula despues de verse.
    QPointer<Bienvenida> m_bienvenida;

    // Cada cuanto se rehace la copia en memoria mientras se indexa. Ya no hay
    // reloj de teclas: con la ventana delante no se rehace, se escriba o no.
    QElapsedTimer m_desdeLaUltimaRecogida;

    QTimer* m_relojDeRecarga = nullptr;  // rehacer la copia en memoria sin molestar

    std::unique_ptr<TemaSistema> m_temaSistema;
    std::unique_ptr<AtajoGlobal> m_atajo;
    // El segundo atajo: el del portapapeles. Es otro objeto porque cada uno
    // registra su combinacion en su propia ventana de mensajes.
    std::unique_ptr<AtajoGlobal> m_atajoDelPortapapeles;
    std::unique_ptr<AtajoGlobal> m_atajoDeLaCaptura;
    Recorte* m_recorte = nullptr;

    Portapapeles m_portapapeles;
    VigilanteDelPortapapeles* m_vigilanteDelPortapapeles = nullptr;
    // Cual se esta editando ahora mismo, o 0. Al editar, la barra deja de
    // buscar y pasa a ser el texto de eso.
    qint64 m_editando = 0;
    std::unique_ptr<VentanaLemon> m_ventana;
    std::unique_ptr<IconoBandeja> m_bandeja;
};

}  // namespace lemon

// El navegador de verdad: arrancarlo, hablarle, y matarlo pase lo que pase.
//
// ── por qué esto vive en su propio proceso ──────────────────────────────────
//
// Como `lemon-http`, y por las mismas dos razones. La tercera regla: un
// navegador que no responde no puede congelar la ventana. Y la octava: esta
// carpeta es la tercera —y última— salida prevista del equipo, escrita con
// nombre propio en `PruebaSinInternet` para que añadir una cuarta tenga que ser
// un acto deliberado.
//
// El enchufe es TCP a `127.0.0.1` y a un puerto que elige el sistema. No sale
// de la máquina: quien sale es el navegador, y a dónde puede ir lo decide el
// permiso, no esta clase.
//
// ── por qué se mata siempre, y por qué hicieron falta tres cosas ────────────
//
// Un Chromium huérfano no es basura en el disco: **sigue cargando páginas y
// gastando datos**. Y no se ve, porque no tiene ventana.
//
// La primera versión hacía lo obvio —`terminate()`, y si no, `kill()`— y dejaba
// escapar a los hijos. Un Chromium son unos veinticinco procesos, y matar al
// padre los deja huérfanos y vivos. Peor: `terminate()` en Windows manda
// `WM_CLOSE` a las ventanas del proceso, y **en modo sin ventana no hay
// ninguna**, así que no hacía nada y siempre se acababa en el `kill()`. Veinte
// corridas dejaron cuatrocientos noventa y ocho procesos gastando datos.
//
// Ahora se cierra por tres caminos, de más limpio a más bruto:
//
// 1. **`Browser.close` por CDP.** Es la puerta buena: Chromium cierra su árbol
//    entero él solo. Va **antes** de tocar el enchufe, porque después ya no hay
//    por dónde pedírselo.
// 2. `terminate()` y `kill()` sobre el proceso, como antes.
// 3. **Un objeto de trabajo de Windows**, que es el que de verdad garantiza que
//    no quede nada. El navegador se mete en él al arrancar, y al soltarlo el
//    sistema mata todo lo que haya dentro. Cubre lo que ningún cuidado al
//    cerrar puede cubrir: que a `lemon-web` lo maten, o que reviente.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The actual browser: start it, talk to it, and kill it whatever happens.
//
// Its own process, like `lemon-http`, for the same two reasons. The third rule:
// a browser that stops answering must not freeze the window. And the eighth:
// this folder is the third — and last — expected way out of the machine, written
// by name in `PruebaSinInternet` so that adding a fourth has to be deliberate.
//
// An orphaned Chromium is not disk rubbish: it keeps loading pages and burning
// data, invisibly, because it has no window. The first version did the obvious
// thing and let the children escape — a Chromium is some twenty-five processes,
// and killing the parent orphans the rest. Worse, `terminate()` on Windows sends
// WM_CLOSE to the process's windows, and in headless mode there are none.
//
// So it now closes three ways: `Browser.close` over CDP, then terminate/kill,
// then a Windows job object that the OS empties for us — which is the only thing
// that covers `lemon-web` itself being killed.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include "Centinela.h"
#include "Chromium.h"
#include "Guardia.h"
#include "lemon/Tramas.h"

class QProcess;
class QTcpSocket;
class QTemporaryDir;

namespace lemon {

// Una pestaña abierta, con la sesión por la que se le habla.
//
// Las dos cosas van juntas porque **una sin la otra no sirve**: el
// identificador de la pestaña vale para cerrarla, pero cualquier orden que
// actúe sobre lo que hay dentro va dirigida a su sesión.
struct Pestana {
    QString id;
    QString sesion;

    bool vale() const { return !id.isEmpty() && !sesion.isEmpty(); }
};

// El proceso del navegador y la conexión CDP, juntos.
//
// Van juntos y no separados porque **no tienen vida el uno sin el otro**: el
// puerto sale del perfil que crea el arranque, y la conexión no sobrevive a que
// el proceso se muera. Separarlos daría dos objetos que solo se pueden usar en
// un orden.
class Navegador : public QObject {
    Q_OBJECT

public:
    explicit Navegador(QObject* padre = nullptr);
    ~Navegador() override;

    Navegador(const Navegador&) = delete;
    Navegador& operator=(const Navegador&) = delete;

    // Cuánto se espera a que el navegador diga por dónde se le habla. Diez
    // segundos de fábrica: un Chromium frío en un disco lento tarda de verdad,
    // y un tope corto convierte un equipo cargado en un fallo de la suite.
    void establecerEsperaDeArranque(int ms);

    // El que se quiera, si se quiere uno concreto. Vacío es el orden de
    // `dondeSeBusca`.
    void establecerNavegadorDichoAMano(const QString& ruta);

    // Ventana visible de fábrica (§3.4). Sin ventana es una decisión que se
    // toma, no lo normal.
    void establecerConVentana(bool si);

    // Cuánto aguanta el navegador sin que nadie le pida nada antes de que se
    // le tumbe. Cinco minutos de fábrica.
    //
    // ── por qué esto existe, además de cerrar bien ──────────────────────────
    //
    // Un navegador olvidado **no es basura parada**: sigue cargando páginas,
    // ejecutando temporizadores y gastando datos, y no se ve. Cerrar bien solo
    // funciona si se llega a cerrar, y hay maneras de no llegar: una macro
    // colgada en un bucle de Lua, un paso esperando algo que no llega, alguien
    // que dejó el ayudante abierto y se fue a comer.
    //
    // Cinco minutos porque cualquier hueco legítimo es mucho más corto: las
    // esperas preguntan al navegador cada cien milisegundos, así que un `wait`
    // de un minuto lo toca seiscientas veces. Estar cinco minutos sin hablarle
    // significa que ya no se está usando.
    //
    // Cero lo apaga. **No se apaga en el producto**: está para el día en que
    // alguien tenga una razón, y para que esa razón se escriba.
    void establecerCuantoAguantaSinQueLeHablen(int ms);

    // Los sitios que la macro declaró en `-- requires: browser(...)`.
    //
    // **Se puede no llamar, y entonces no pasa nada**: la guardia empieza con
    // la lista vacía y con la lista vacía no sale ni una petición. Que el
    // estado de fábrica sea «cerrado» y no «abierto» es lo que hace que
    // olvidarse de declarar sea un fallo ruidoso y no un agujero callado.
    void declararLosSitios(const QStringList& sitios);
    const Guardia& guardia() const { return m_guardia; }

    // Arranca y se conecta. Deja en `porque` qué falló.
    bool abrir(QString* porque);
    bool estaAbierto() const;

    // Qué navegador acabó corriendo. Va al reporte: es parte de la evidencia.
    ElNavegador cual() const { return m_cual; }
    QString version() const { return m_version; }

    // Una orden de CDP, y su respuesta. Bloquea hasta que conteste o se acabe
    // el tiempo.
    //
    // Bloquear está bien aquí y no en la ventana: esto es un proceso aparte
    // cuyo único trabajo es esperar al navegador.
    bool pedir(const QString& metodo, const QJsonObject& con, QJsonObject* respuesta,
               QString* porque, int topeMs = 30000);

    // Lo mismo, pero dirigido a una pestaña concreta. Por el enchufe del
    // navegador se habla del navegador; las órdenes de una página van con el
    // identificador de la sesión que las atiende.
    bool pedirEnLaSesion(const QString& sesion, const QString& metodo,
                         const QJsonObject& con, QJsonObject* respuesta, QString* porque,
                         int topeMs = 30000);

    // Abre una pestaña y la lleva a una dirección.
    //
    // ── por qué en dos pasos y no de una ────────────────────────────────────
    //
    // Se puede crear una pestaña ya con su dirección, y es lo que parece
    // natural. **Pero entonces la navegación arranca antes de que la guardia
    // exista en esa sesión**, y la primera petición —justo la de la dirección a
    // la que iba— sale sin pasar por ella.
    //
    // Se vio de verdad: la pestaña llegaba enganchada con la dirección ya
    // puesta y la guardia decía «cero peticiones vistas», que se lee
    // exactamente igual que «todo permitido».
    //
    // Así que se abre en blanco, se le pone la guardia, y **después** se
    // navega.
    bool abrirPestana(const QString& url, Pestana* fuera, QString* porque);
    bool cerrarPestana(const Pestana& cual, QString* porque);

    // Qué hacer con un `alert`, un `confirm` o un `prompt` **antes de que
    // aparezca**.
    //
    // ── por qué de fábrica se acepta y no se ignora ─────────────────────────
    //
    // Un diálogo nativo al que nadie contesta **cuelga la sesión**: el
    // navegador se queda parado esperando y todo lo que venga detrás se agota
    // por tiempo. Es de los fallos que cuestan una tarde, porque el síntoma —«se
    // quedó colgado»— no se parece en nada a la causa.
    //
    // Así que siempre se contesta. `web.dialog` cambia la respuesta; no cambia
    // que la haya.
    void decidirQueHacerConLosDialogos(bool aceptar, const QString& queEscribir);

    // Cuántas peticiones tiene el navegador en vuelo ahora mismo.
    //
    // Es lo que hace falta para `wait_idle` en una aplicación de una sola
    // página, donde el `wait` de un selector llega **antes** de que los datos
    // estén. Contarlas aquí y no preguntárselo a la página es lo único que ve
    // las peticiones que la página lanza sin tocar el DOM.
    int peticionesEnVuelo() const { return m_enVuelo; }

    // Atiende lo que llegue durante un rato, sin pedir nada.
    //
    // **Es lo que deja que la guardia haga su trabajo.** Una petición parada
    // esperando permiso llega como evento, y si no hay nadie leyendo, la página
    // se queda colgada y la guardia no decide nada. Todo lo que espera —cargar
    // una página, un `wait`— acaba pasando por aquí.
    void atenderUnRato(int ms);

    // Lo mata y borra el perfil. Se llama solo al destruirse; está aquí porque
    // a veces hay que cerrarlo antes de que se destruya el objeto.
    void cerrar();

private:
    int mandar(const QString& metodo, const QJsonObject& con, const QString& sesion);
    void atenderUnEvento(const QString& metodo, const QJsonObject& params,
                         const QString& sesion);
    bool ponerLaGuardia(QString* porque);
    void meterloEnSuJaula();
    void ponerElCentinela();
    QString porQueSeMurio() const;
    QString esperarLaSesionDe(const QString& pestana, int ms);

    bool arrancarElProceso(QString* porque);
    bool esperarElPuerto(int* puerto, QString* ruta, QString* porque);
    bool enchufar(int puerto, const QString& ruta, QString* porque);
    bool leerHastaQueLlegue(int cual, QJsonObject* respuesta, QString* porque, int topeMs);

    // El objeto de trabajo de Windows, como `void*` para no meter `windows.h`
    // en un encabezado que incluye medio proyecto.
    void* m_trabajo = nullptr;

    QProcess* m_proceso = nullptr;
    QTcpSocket* m_enchufe = nullptr;
    QTemporaryDir* m_perfil = nullptr;

    Desempaquetador m_troceador;
    Guardia m_guardia;
    Centinela m_centinela;
    int m_cuantoAguanta = 5 * 60 * 1000;
    bool m_dialogosAceptar = true;
    QString m_dialogosEscribir;
    int m_enVuelo = 0;
    // De qué sesión se habla con cada pestaña. Se llena cuando el navegador
    // avisa de que se ha enganchado a una, que es lo único que lo sabe.
    QHash<QString, QString> m_sesionDe;
    ElNavegador m_cual;
    QString m_version;
    QString m_dichoAMano;
    bool m_conVentana = true;
    int m_esperaMs = 10000;
    int m_siguienteId = 1;
};

}  // namespace lemon

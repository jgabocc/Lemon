// La ventana de Lemon: sin marco, sin barra de tareas, siempre encima y con
// fondo transparente. Aparece centrada arriba en el monitor donde está el
// cursor, y al cerrarse descarta todo su estado.
//
// La ventana pinta el vidrio —la barra, el panel y la rodaja— y encima coloca
// los widgets de verdad: el campo de texto, las pestañas, la lista y el pie.
// Cada uno vive dentro de una caja que se recorta al crecer, para que durante
// la apertura el contenido asome igual que en la maqueta.
#pragma once

#include <QElapsedTimer>
#include <QWidget>

#include "ArbolDeDatos.h"
#include "MenuDeAcciones.h"
#include "lemon/Buscador.h"
#include "lemon/Flujo.h"
#include "lemon/Respuestas.h"
#include "lemon/Escaner.h"
#include "lemon/Theme.h"

class QGraphicsOpacityEffect;
class QParallelAnimationGroup;
class QPropertyAnimation;
class QSoundEffect;
class QTimer;

namespace lemon {

class Ajustes;
class BarraPestanas;
class BotonBarra;
class CampoBusqueda;
class Indice;
class Miniaturas;
class PanelDetalles;
class ListaResultados;
class PieVentana;
class MensajeConAcciones;
class VistaComandos;
class VistaConfiguracion;
class ProveedorIconos;
enum class Pestana;

class Preparando;

class VentanaLemon : public QWidget {
    Q_OBJECT

    // Las cuatro cosas que se mueven al abrir. Cada una con su curva y su
    // duración, tal como las lista la sección 1.4.
    Q_PROPERTY(qreal apertura READ apertura WRITE establecerApertura)
    Q_PROPERTY(qreal anchoBarra READ anchoBarra WRITE establecerAnchoBarra)
    Q_PROPERTY(qreal altoPanel READ altoPanel WRITE establecerAltoPanel)
    Q_PROPERTY(qreal opacidadContenido READ opacidadContenido
                   WRITE establecerOpacidadContenido)
    // El panel lateral se despliega de 0 a 214 en 320 ms.
    Q_PROPERTY(qreal anchoDetalles READ anchoDetalles WRITE establecerAnchoDetalles)

public:
    // Sin proveedor de iconos la ventana funciona igual: las filas enseñan la
    // inicial en vez del icono. Las pruebas la construyen así.
    VentanaLemon(Indice* indice = nullptr, ProveedorIconos* iconos = nullptr,
                 Miniaturas* miniaturas = nullptr, QWidget* padre = nullptr);
    ~VentanaLemon() override;

    // Muestra la ventana en el monitor donde esté el cursor y le da el foco.
    void mostrar();
    // Oculta y descarta la sesión: la próxima vez abre limpia.
    void ocultar();

    // Si perder la activación la esconde. Se apaga mientras hay algo nuestro
    // puesto delante que se activa solo, como el velo de la bienvenida.
    void establecerSeEscondeAlPerderElFoco(bool si);

    // Si perder la activación tiene que esconderla. La decisión va aparte del
    // suceso para poder comprobarla: el instante que hacía daño dura
    // milisegundos y no se puede dejar quieto en una prueba.
    static bool hayQueEsconderseAlPerderElFoco(bool seEsconde, bool llegoATenerElFoco,
                                               bool algoNuestroDelante);

    // Lemon está esperando a algo que se le pidió: una consulta, una petición o
    // una macro. La ruedita del pie gira y el texto dice a qué.
    //
    // **Se pinta antes de empezar, no después.** Lo que tarda corre dando
    // vueltas al bucle de eventos, así que la ventana puede seguir pintando
    // mientras; lo que faltaba era decir que estaba en ello.
    void esperando(bool si, const QString& que = QString());

    // Decir algo **sin tapar nada**: en el pie, un momento, y se va.
    //
    // Un aviso de los de siempre cambia el modo de la ventana y se lleva por
    // delante lo que hubiera puesto. Para «copiado» eso es justo lo que no se
    // puede hacer: quien copia un valor de una respuesta sigue mirando la
    // respuesta, y perderla para que le digan que copio seria un mal trato.
    void decirEnElPie(const QString& texto, int cuantoMs = 2000);

    // Si hay algo puesto delante que lo puso alguien a proposito -un aviso,
    // la respuesta de una consulta-, una lista de resultados que llegue por
    // su cuenta no lo sustituye.
    bool hayAlgoPuestoDelante() const;
    void alternar();

    // Le da a la ventana con qué preferencias trabajar. Con esto aparece el
    // engranaje de la barra y la pantalla de configuración detrás del panel.
    void prepararConfiguracion(Ajustes* ajustes);
    VistaConfiguracion* configuracion() const { return m_config; }
    void abrirConfiguracion();

    // ── la sesión de comandos ───────────────────────────────────────────
    //
    // Tres estados: buscando, mirando lo que se va a ejecutar, y con la
    // sesión abierta. La barra se vuelve azul en los dos últimos.
    // Los modos de la ventana. Una función nueva no trae una pantalla nueva:
    // es un modo más de estos.
    enum class Modo {
        Buscando,
        VistaPrevia,
        EnSesion,
        Portapapeles,
        Destinos,  // eligiendo dónde abrir lo que estaba elegido
        Aviso,
        // Lo que contestó una API o una consulta, como árbol. **La misma
        // lista, la misma barra y el mismo pie**: no es una ventana nueva.
        Respuesta,
    };

    void establecerModo(Modo modo);
    Modo modo() const { return m_modo; }
    VistaComandos* comandos() const { return m_comandos; }

    // ── el árbol de una respuesta ──────────────────────────────────
    //
    // Lo usan las dos fases: la respuesta de una petición (F) y las filas de una
    // consulta (G). El mismo árbol, la misma lista y el mismo filtro al escribir.
    void ensenarElArbol(const QJsonValue& que, const QString& cabecera);
    void salirDelArbol();
    ArbolDeDatos& elArbol() { return m_arbol; }
    bool ensenandoUnArbol() const { return m_modo == Modo::Respuesta; }
    // Escape sobre un árbol lo cierra; sobre una consulta corriendo, la corta.
    void redibujarElArbol();
    // El texto del pie cambia con el modo.
    // El prefijo que hay que teclear. Se enseña en el pie y en la chapa de la
    // sesión, y cambia si alguien lo cambia en la configuración.
    void establecerPistaDeComandos(const QString& pista);

    // Sin transparencia el vidrio se pinta opaco: es lo que pide quien nota
    // tirones al abrir Lemon sobre un juego.
    void establecerTransparencia(bool con);
    // "cursor", "principal", o el número de una pantalla concreta.
    void establecerMonitor(const QString& donde);

    void aplicarTema(const Tema& tema);

    // Decir algo en el pie de la ventana.
    //
    // Es el único sitio donde Lemon habla. No hay globos de la bandeja: un
    // aviso que salta encima de lo que estés haciendo es justo lo que un
    // buscador no tiene que hacer. Si la ventana no está delante, no se dice
    // nada, que es lo correcto: nadie estaba mirando.
    void decir(const QString& texto);

    // Decir algo y desaparecer.
    //
    // Es la forma que tiene Lemon de contarte que algo pasó: aparece con su
    // animación de siempre, la barra dice una frase en lugar del hueco de
    // escribir, y al segundo se va con la misma animación al revés. Sin panel,
    // sin lista, sin robar el foco a nadie.
    //
    // Es lo que se usa para «Captura guardada» o «Copiado», y lo que se usará
    // para cualquier otra cosa que Lemon tenga que decir.
    // Un mensaje de Lemon: la ventana aparece con su animación, la barra dice
    // una frase en lugar del hueco de escribir, y se va con la misma
    // animación al revés. Sin panel y sin robar el foco.
    //
    // **`cuantoMs = 0` significa que se queda hasta que lo descarten**, con
    // una tecla o un clic. Un segundo basta para «copiado» y no basta para
    // leer el resultado de una macro, que es lo que pidió que existiera.
    void avisarYDesaparecer(const QString& texto, int cuantoMs = 1000);
    bool estaAvisando() const { return m_modo == Modo::Aviso; }
    QString textoDelAviso() const { return m_aviso; }
    // Quitar el aviso que esté puesto. Devuelve si había alguno.
    //
    // Se va con su animación, que es lo correcto cuando lo descarta una
    // persona: se abrió con una curva y se va con la misma al revés.
    bool descartarElAviso();
    // Y olvidarlo **de golpe**, sin animación y sin esconder la ventana.
    //
    // Es lo que hace falta al dejar la ventana como estaba entre dos casos de
    // prueba: la animación esconde la ventana **después**, cuando termina, y
    // el caso siguiente se la encontraba escondida sin que nadie la cerrara.
    void olvidarElAviso();

    // ── el mensaje que pide algo ───────────────────────────────
    //
    // El mismo modo, la misma animación, la misma barra y el mismo pie: **no hay
    // pantalla nueva**. Lo que cambia es que este espera, y que descartarlo
    // equivale a no hacer nada.
    //
    // Devuelve la acción elegida, o vacío si se descartó. **Con la ventana
    // cerrada no se abre para preguntar** —regla 4—: devuelve vacío y quien
    // llame decide, que es el mismo criterio que se escribió para `ask`.
    QString preguntarConAcciones(const QString& texto, const QStringList& acciones,
                                 const QString& segura = QString(),
                                 bool copiable = false);
    // Y a pedir texto escrito, **con la barra de siempre**.
    //
    // La barra ya es el campo de Lemon: para escribir una respuesta no hace
    // falta inventar otro, ni levantar un cuadro del sistema con su propia caja
    // de texto. Enter acepta, Escape cancela. Devuelve si se aceptó.
    // Pedir algo escrito. `clase` dice de qué tiene que ser: si lo escrito no
    // vale, **no se cierra**; se dice qué hacía falta y se sigue esperando.
    //
    // Cerrarse devolviendo lo que sea sería peor que no preguntar: la macro se
    // encuentra un texto donde esperaba un número y hace la cuenta con basura.
    bool preguntarPorTexto(
        const QString& pregunta, QString* respuesta,
        const QString& valorInicial = QString(),
        ClaseDeRespuesta clase = ClaseDeRespuesta::Texto);
    bool estaPreguntando() const { return m_preguntando; }
    MensajeConAcciones* elMensaje() const { return m_mensaje; }

    // ── el menú del clic derecho ───────────────────────────────
    //
    // Lo mismo que el panel, por otra puerta. La lista de acciones no se decide
    // aquí: viene de fuera, ya montada, y la ventana solo la pinta.
    void ensenarElMenu(const QList<Accion>& acciones, const QPoint& dondeEnLaLista);
    MenuDeAcciones* elMenu() const { return m_menu; }

    // La ruedita del pie, mientras Lemon mira el disco.
    void establecerMirandoElDisco(bool mirando, const QString& queCuenta = QString());

    // ── la primera vez ─────────────────────────────────
    //
    // Mientras se hace la lista del equipo por primera vez, el panel entero es
    // esto y **no se busca**: media lista contesta mal, no contesta menos.
    void establecerPreparando(bool preparando, const lemon::ProgresoEscaneo& estado);
    bool preparando() const { return m_preparando; }

    // Deja listo el sonido de aparecer.
    //
    // Va aparte del constructor a propósito. Preparar el aparato de sonido de
    // Windows cuesta bastante y para el hilo que lo pide; hacerlo al construir
    // la ventana se comía los primeros fotogramas de la animación de abrir, y
    // hacerlo al abrir, más todavía. Se pide una vez al arrancar Lemon, que
    // pasa en la bandeja y sin nada que animar.
    // Donde esta cada pieza en la pantalla.
    //
    // Lo pide la bienvenida, que dibuja un velo por encima de todo y abre un
    // hueco justo sobre la pieza de la que esta hablando. Van en coordenadas
    // de pantalla porque el velo es otra ventana, no un hijo de esta.
    enum class Pieza { Todo, Barra, Pestanas, Lista, Engranaje };
    QRect zonaEnPantalla(Pieza cual) const;

    void prepararElSonido();
    void establecerSonido(bool suena) { m_sonarAlAbrir = suena; }
    const Tema& tema() const { return m_tema; }

    // Lo que hay escrito ahora mismo.
    QString consulta() const;
    void establecerConsulta(const QString& texto);

    // Tira la pantalla de configuración para que se vuelva a construir.
    //
    // Sus textos se piden al montar cada fila, así que cambiar de idioma no se
    // nota ahí dentro hasta que se rehace. Si está abierta se espera a que se
    // cierre: quitarla de debajo de quien la está usando sería peor.
    void rehacerLaConfiguracion();
    void limpiarConsulta();

    // Volver al punto de partida: sin texto, sin seleccion, pestana Todo y modo
    // de busqueda. Lo usa la herramienta de pruebas entre un caso y el
    // siguiente, y es lo mismo que hace un cierre normal.
    void volverAEmpezar();

    // La fila elegida ahora mismo, o nada.
    const Resultado* loElegido() const;
    // Enseña unos resultados y actualiza pestañas y pie.
    void mostrarResultados(const Resultados& resultados);
    // Igual, pero sin perder lo que estuviera elegido. Se usa cuando la lista
    // se rehace sin que el usuario haya tocado nada.
    void mostrarResultadosSinPerderLoElegido(const Resultados& resultados);

    Pestana pestanaActiva() const;
    ListaResultados* lista() const { return m_lista; }

    qreal apertura() const { return m_apertura; }

    // Si la animación de apertura sigue corriendo.
    //
    // ── para qué hace falta preguntarlo ─────────────────────────────────────
    //
    // Para que nadie tenga que esperar un tiempo fijo a que acabe. Las pruebas
    // esperaban 700 y 800 ms a una animación de 500, y eso es margen, no
    // certeza: un tirón del sistema de 250 ms —una pausa del recolector, el
    // disco, el compositor— se lo come y la prueba se pone roja sin que nada
    // esté mal.
    //
    // Es la misma regla que Lemon Pie aplica a los navegadores y la fase T1 a
    // los casos de interfaz: **se espera a una condición, no al reloj**. Una
    // suite con esperas fijas falla en la máquina de otro.
    bool abriendo() const;
    qreal anchoBarra() const { return m_anchoBarra; }
    qreal altoPanel() const { return m_altoPanel; }
    qreal opacidadContenido() const { return m_opacidadContenido; }
    qreal anchoDetalles() const { return m_anchoDetalles; }

    void establecerApertura(qreal v);
    void establecerAnchoBarra(qreal v);
    void establecerAltoPanel(qreal v);
    void establecerOpacidadContenido(qreal v);
    void establecerAnchoDetalles(qreal v);

signals:
    void cerrada();
    void consultaCambio(const QString& texto);
    void pestanaCambio(lemon::Pestana p);
    void abrirPedido(const lemon::Resultado& r);
    void abrirLaWebPedido(const QString& texto);
    void favoritoAlternado(const lemon::Resultado& r);
    void configuracionPedida();
    void ajusteCambiado(const QString& clave, const QVariant& valor);
    void revisionIndicePedida();
    // Escape con una macro en marcha la corta, y no cierra nada. Quien
    // sabe si hay alguna es la aplicacion, no la ventana.
    void cortarLaMacroPedido(bool* seCorto);
    // Escape sobre un arbol lo cierra, y **corta lo que lo estuviera
    // trayendo**: una consulta viva al otro lado se sigue comiendo el
    // servidor mientras quien la lanzo cree que la paro.
    void arbolCerrado();
    // Copiar un nodo. Lo hace la aplicacion y no la ventana: el portapapeles
    // tiene sus reglas -las de la fase D2- y estan de aquel lado.
    void copiarDelArbolPedido(const QString& que);
    // Lo que se eligió en el menú. Quién lo hace es la aplicación: la ventana
    // no sabe mover archivos, y no tiene por qué.
    void delMenuPedido(lemon::QueHacer que);
    // Y que alguien decida que cabe hacer con lo senalado.
    void menuPedido(const QPoint& donde);

private:
    // Escape pasa por dos sitios: el campo de búsqueda lo atiende cuando
    // tiene el foco -que es casi siempre- y la ventana cuando no. Los dos
    // tienen que mirar lo mismo antes de cerrar nada.
    bool seLoLlevoLaMacro();

signals:
    // En el portapapeles: fijar o soltar, editar, y quitar lo elegido.
    void fijarPedido();
    void editarPedido();
    void quitarDelPortapapelesPedido();
    // Algo dejó de existir: hay que volver a buscar.
    void algoDesaparecio(const QString& ruta);
    void avisoPedido(const QString& texto);
    // Probar una macro sin guardarla, desde el editor de la configuración.
    void macroDePruebaPedida(const QString& fuente);
    void peticionDePruebaPedida(const QString& nombre);
    void flujoDePruebaPedido(const lemon::Flujo& cual);
    // Enter con la sesión abierta o con el prefijo escrito.
    void comandoPedido(const QString& texto);
    // Escape dentro de la sesión: cortar lo que corre, o cerrarla.
    void salirDeLaSesionPedido();
    void comandoAnteriorPedido(int haciaAtras);
    // Ctrl+Enter en la búsqueda: «esto, pero ábrelo en otro sitio».
    void destinoPedido(const QList<lemon::Resultado>& cuales);
    // Dentro del selector: abrir ahí, o abrir ahí y quedarse con ese destino
    // para todos los archivos de ese tipo.
    void abrirEnElDestinoPedido(const lemon::Destino& destino, bool siempre);

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;

private:
    QScreen* pantallaDelCursor() const;
    void colocarEnPantalla();
    void descartarSesion();

    void crearContenido(Indice* indice, ProveedorIconos* iconos, Miniaturas* miniaturas);
    void abrirODerrarLosDetalles();
    void irseComoVino();
    void recolocarContenido();
    void actualizarPie();
    // Lo que haria Enter ahora mismo, o nada. Una sola cuenta para
    // quien lo hace y para quien lo cuenta en el pie.
    const Resultado* loQueHariaEnter() const;
    void trasMostrarResultados(const Resultados& resultados);

    void prepararAnimaciones();
    void arrancarApertura();
    void pararTodo();
    void latido();  // un fotograma de la respiración y del giro del halo

    // Geometría, en coordenadas de la ventana. Sale entera de la sección 1.3,
    // interpolada por el estado de la animación.
    QRectF areaEscenario() const;
    QRectF areaBarra() const;
    QRectF areaBarraCompleta() const;  // como si ya estuviera abierta
    QRectF areaPanel() const;
    QRectF areaPanelCompleto() const;
    QRectF areaRodaja() const;
    QRect areaRodajaConHalo() const;

    void pintarRodaja(QPainter& p) const;

    Tema m_tema = Tema::oscuro();

    qreal m_apertura = 0.0;
    qreal m_anchoBarra = 0.0;
    qreal m_altoPanel = 0.0;
    qreal m_opacidadContenido = 0.0;
    qreal m_anchoDetalles = 0.0;

    bool m_cerrando = false;
    bool m_transparencia = true;
    bool m_llegoATenerElFoco = false;
    bool m_seEscondeAlPerderElFoco = true;
    QString m_monitor = QStringLiteral("cursor");

    QWidget* m_cajaBarra = nullptr;
    QWidget* m_cajaPanel = nullptr;
    QGraphicsOpacityEffect* m_opacidadBarra = nullptr;
    QGraphicsOpacityEffect* m_opacidadPanel = nullptr;

    CampoBusqueda* m_campo = nullptr;
    BarraPestanas* m_pestanas = nullptr;
    ListaResultados* m_lista = nullptr;
    PieVentana* m_pie = nullptr;
    PanelDetalles* m_detalles = nullptr;
    // El sonido de aparecer. Nulo mientras nadie lo pida.
    QSoundEffect* m_sonidoAbrir = nullptr;
    bool m_sonarAlAbrir = true;

    QString m_aviso;            // lo que dice la barra en el modo aviso
    QTimer* m_relojDelAviso = nullptr;
    QTimer* m_relojDelPie = nullptr;
    // ¿Fue el aviso el que abrió la ventana?
    //
    // De eso depende adónde se vuelve al descartarlo: si la ventana ya estaba
    // abierta, quien lee el aviso sigue trabajando y se vuelve a buscar. Si la
    // abrió el aviso —«copiado»—, se va como vino.
    bool m_avisoAbrioLaVentana = false;

    BotonBarra* m_engranaje = nullptr;
    BotonBarra* m_salirSesion = nullptr;  // la cruz de volver de los comandos
    VistaComandos* m_comandos = nullptr;
    VistaConfiguracion* m_config = nullptr;
    QString m_prefijoComandos = QStringLiteral(">");
    bool m_configCaducada = false;
    Modo m_modo = Modo::Buscando;
    // El arbol de lo que contesto una API o una consulta.
    MensajeConAcciones* m_mensaje = nullptr;
    Preparando* m_preparando_panel = nullptr;
    bool m_preparando = false;
    MenuDeAcciones* m_menu = nullptr;
    bool m_preguntando = false;
    bool m_pidiendoTexto = false;
    ArbolDeDatos m_arbol;
    QString m_cabeceraDelArbol;
    Ajustes* m_ajustes = nullptr;
    Indice* m_indice = nullptr;
    ProveedorIconos* m_iconos = nullptr;

    QParallelAnimationGroup* m_animApertura = nullptr;
    QPropertyAnimation* m_animDetalles = nullptr;
    QTimer* m_latido = nullptr;
    QElapsedTimer m_reloj;
};

}  // namespace lemon

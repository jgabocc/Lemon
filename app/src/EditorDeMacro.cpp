#include "EditorDeMacro.h"

#include <QAbstractItemView>
#include <QCompleter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QKeyEvent>
#include <QPainter>
#include <QProcess>
#include <QScrollBar>
#include <QStringListModel>
#include <QTextBlock>
#include <QTimer>

#include "Fuentes.h"
#include "PuenteDeMacro.h"
#include "QueHaceCadaVerbo.h"
#include "lemon/plataforma/IntegracionWindows.h"
#include "ResaltadorLua.h"
#include "Verbos.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

// Cuánto se espera desde la última tecla antes de revisar.
//
// Revisar cuesta un proceso, así que no se hace por tecla. Un cuarto de segundo
// es lo que se tarda en dejar de escribir sin que parezca que tarda.
constexpr int kEsperaAntesDeRevisar = 250;

// Lo de Lua base que se ofrece. El lenguaje es pequeño y no cambia, así que una
// lista fija basta: montar un servidor de lenguaje para esto sería desmedido.
//
// Solo lo que **sobrevive al encierro** de `Interprete`. Ofrecer `io.open`
// enseñaría una mentira: no está.
const char* const kDeLua[] = {
    "for ",  "if ",     "then",   "else",  "elseif ", "end",     "while ",
    "do",    "local ",  "function ", "return ", "break", "repeat", "until ",
    "ipairs(", "pairs(", "tonumber(", "tostring(", "type(", "assert(",
    "error(", "pcall(", "select(", "table.insert(", "table.concat(",
    "table.sort(", "string.format(", "string.sub(", "string.find(",
    "string.gsub(", "string.rep(", "string.lower(", "string.upper(",
    "math.floor(", "math.ceil(", "math.max(", "math.min(", "math.abs("};

}  // namespace

// ── el margen de números ────────────────────────────────────────────────────

MargenDeLineas::MargenDeLineas(EditorDeMacro* editor)
    : QWidget(editor), m_editor(editor) {}

QSize MargenDeLineas::sizeHint() const {
    return {m_editor->anchoDelMargen(), 0};
}

void MargenDeLineas::paintEvent(QPaintEvent* e) { m_editor->pintarMargen(e); }

// ── el editor ───────────────────────────────────────────────────────────────

EditorDeMacro::EditorDeMacro(QWidget* padre) : QPlainTextEdit(padre) {
    setObjectName(QStringLiteral("macro-editor"));
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setTabStopDistance(4 * fontMetrics().horizontalAdvance(QLatin1Char(' ')));

    m_resaltador = new ResaltadorLua(document());
    m_margen = new MargenDeLineas(this);

    m_modelo = new QStringListModel(this);
    m_lista = new QCompleter(m_modelo, this);
    m_lista->setWidget(this);
    m_lista->setCompletionMode(QCompleter::PopupCompletion);
    m_lista->setCaseSensitivity(Qt::CaseInsensitive);
    connect(m_lista, QOverload<const QString&>::of(&QCompleter::activated), this,
            &EditorDeMacro::meterLoElegido);

    m_relojDeRevision = new QTimer(this);
    m_relojDeRevision->setSingleShot(true);
    m_relojDeRevision->setInterval(kEsperaAntesDeRevisar);
    connect(m_relojDeRevision, &QTimer::timeout, this, &EditorDeMacro::revisarAhora);

    connect(this, &QPlainTextEdit::textChanged, this,
            &EditorDeMacro::alCambiarElTexto);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this,
            &EditorDeMacro::alMoverElCursor);
    connect(this, &QPlainTextEdit::blockCountChanged, this,
            [this](int) { setViewportMargins(anchoDelMargen(), 0, 0, 0); });
    connect(this, &QPlainTextEdit::updateRequest, this,
            [this](const QRect& r, int dy) {
                if (dy)
                    m_margen->scroll(0, dy);
                else
                    m_margen->update(0, r.y(), m_margen->width(), r.height());
            });

    setViewportMargins(anchoDelMargen(), 0, 0, 0);
}

EditorDeMacro::~EditorDeMacro() {
    if (m_revisor) {
        m_revisor->disconnect(this);
        m_revisor->kill();
    }
}

void EditorDeMacro::aplicarTema(const Tema& tema) {
    m_tema = tema;
    setFont(Fuentes::datos(13));
    setTabStopDistance(4 * fontMetrics().horizontalAdvance(QLatin1Char(' ')));

    QPalette p = palette();
    p.setColor(QPalette::Base, tema.solido);
    p.setColor(QPalette::Text, tema.texto);
    setPalette(p);

    if (m_resaltador) m_resaltador->aplicarTema(tema);
    repintarLoDeSiempre();
    m_margen->update();
}

int EditorDeMacro::anchoDelMargen() const {
    int digitos = 1;
    for (int n = qMax(1, blockCount()); n >= 10; n /= 10) ++digitos;
    return 12 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digitos;
}

void EditorDeMacro::pintarMargen(QPaintEvent* e) {
    QPainter p(m_margen);
    p.fillRect(e->rect(), m_tema.solido);

    QTextBlock bloque = firstVisibleBlock();
    int n = bloque.blockNumber();
    qreal arriba = blockBoundingGeometry(bloque).translated(contentOffset()).top();

    p.setFont(font());
    while (bloque.isValid() && arriba <= e->rect().bottom()) {
        const qreal alto = blockBoundingRect(bloque).height();
        if (bloque.isVisible() && arriba + alto >= e->rect().top()) {
            // La línea del error se ve desde el margen: quien mira el editor no
            // tiene por qué buscar el subrayado.
            const bool mala = (n + 1) == m_lineaMala;
            p.setPen(mala ? m_tema.peligro : m_tema.textoTenue);
            p.drawText(QRectF(0, arriba, m_margen->width() - 6, alto),
                       Qt::AlignTrailing | Qt::AlignVCenter, QString::number(n + 1));
        }
        arriba += alto;
        bloque = bloque.next();
        ++n;
    }
}

void EditorDeMacro::resizeEvent(QResizeEvent* e) {
    QPlainTextEdit::resizeEvent(e);
    const QRect r = contentsRect();
    m_margen->setGeometry(r.left(), r.top(), anchoDelMargen(), r.height());
}

void EditorDeMacro::focusInEvent(QFocusEvent* e) {
    QPlainTextEdit::focusInEvent(e);
    if (m_lista) m_lista->setWidget(this);
}

// ── lo que se resalta al pasar el cursor ────────────────────────────────────

void EditorDeMacro::repintarLoDeSiempre() {
    QList<QTextEdit::ExtraSelection> todas;

    // La línea donde está el cursor.
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection s;
        s.format.setBackground(m_tema.hover);
        s.format.setProperty(QTextFormat::FullWidthSelection, true);
        s.cursor = textCursor();
        s.cursor.clearSelection();
        todas.append(s);
    }

    // La línea con el error, subrayada en ondas. Un error de sintaxis se ve
    // **antes** de ejecutar, y se ve donde está.
    if (m_lineaMala > 0) {
        const QTextBlock b = document()->findBlockByNumber(m_lineaMala - 1);
        if (b.isValid()) {
            QTextEdit::ExtraSelection s;
            s.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
            s.format.setUnderlineColor(m_tema.peligro);
            s.cursor = QTextCursor(b);
            s.cursor.select(QTextCursor::BlockUnderCursor);
            todas.append(s);
        }
    }

    // El `end` o el paréntesis que cierra lo que hay bajo el cursor.
    //
    // Se buscan las dos parejas a la vez porque en Lua las dos existen y quien
    // escribe se pierde igual con las dos.
    const QTextCursor c = textCursor();
    const QString todo = toPlainText();
    const int donde = c.position();
    static const QString kAbren = QStringLiteral("([{");
    static const QString kCierran = QStringLiteral(")]}");
    for (int candidato : {donde, donde - 1}) {
        if (candidato < 0 || candidato >= todo.length()) continue;
        const QChar ch = todo.at(candidato);
        const int abre = kAbren.indexOf(ch);
        const int cierra = kCierran.indexOf(ch);
        if (abre < 0 && cierra < 0) continue;

        const int paso = abre >= 0 ? 1 : -1;
        const QChar busco = abre >= 0 ? kCierran.at(abre) : kAbren.at(cierra);
        int hondo = 0;
        for (int n = candidato; n >= 0 && n < todo.length(); n += paso) {
            if (todo.at(n) == ch) ++hondo;
            else if (todo.at(n) == busco && --hondo == 0) {
                for (int cual : {candidato, n}) {
                    QTextEdit::ExtraSelection s;
                    s.format.setForeground(m_tema.brote);
                    s.format.setFontWeight(QFont::Bold);
                    s.cursor = textCursor();
                    s.cursor.setPosition(cual);
                    s.cursor.setPosition(cual + 1, QTextCursor::KeepAnchor);
                    todas.append(s);
                }
                break;
            }
        }
        break;
    }

    setExtraSelections(todas);
}

void EditorDeMacro::alMoverElCursor() { repintarLoDeSiempre(); }

// ── los permisos, mientras se escribe ───────────────────────────────────────

void EditorDeMacro::alCambiarElTexto() {
    const LoQuePide antes = m_pide;
    m_pide = loQuePideLaMacro(toPlainText());

    if (m_pide.permisos != antes.permisos
        || m_pide.noSeReconocen != antes.noSeReconocen
        || m_pide.hayDeclaracion != antes.hayDeclaracion)
        emit permisosCambiaron(m_pide);

    m_relojDeRevision->start();
    m_margen->update();
}

// ── la revisión de sintaxis ─────────────────────────────────────────────────

void EditorDeMacro::revisarAhora() {
    const QString exe = PuenteDeMacro::rutaDelProceso();
    if (exe.isEmpty()) return;

    // Si había uno mirando, ya no sirve: el texto cambió.
    if (m_revisor) {
        m_revisor->disconnect(this);
        connect(m_revisor, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                m_revisor, &QObject::deleteLater);
        m_revisor->kill();
        m_revisor = nullptr;
    }

    auto* p = new QProcess(this);
    m_revisor = p;
    integracion::queNoSalgaConsola(p);
    connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, p](int, QProcess::ExitStatus) {
                if (m_revisor != p) return;
                const QByteArray linea = p->readAllStandardOutput().trimmed();
                const QJsonObject o =
                    QJsonDocument::fromJson(linea).object();
                const bool bien = o.value(QStringLiteral("ok")).toBool();
                marcarError(bien ? 0 : o.value(QStringLiteral("line")).toInt(),
                            bien ? QString()
                                 : o.value(QStringLiteral("why")).toString());
                m_revisor = nullptr;
                p->deleteLater();
            });

    p->start(exe, {QStringLiteral("--revisar")});
    p->write(toPlainText().toUtf8());
    p->closeWriteChannel();
}

void EditorDeMacro::marcarError(int linea, const QString& porque) {
    if (linea == m_lineaMala && porque == m_porqueMalo) return;
    m_lineaMala = linea;
    m_porqueMalo = porque;
    repintarLoDeSiempre();
    m_margen->update();
    emit revisionHecha(linea, porque);
}

// ── el autocompletado ───────────────────────────────────────────────────────

QString EditorDeMacro::palabraDelante() const {
    QTextCursor c = textCursor();
    c.select(QTextCursor::WordUnderCursor);
    return c.selectedText();
}

QStringList EditorDeMacro::loQueSeOfrece(bool trasLemonPunto) const {
    QStringList fuera;
    if (trasLemonPunto) {
        // Y aquí está lo que lo hace valer: **filtrado por lo que la macro
        // declaró**. Un verbo que no puede pedir sale igual, pero apagado y con
        // la razón al lado. Esconderlo dejaría a alguien pensando que no existe;
        // enseñarlo así convierte la lista en la explicación del modelo.
        for (const DefinicionVerbo& v : catalogoDeVerbos()) {
            const bool puede = v.permiso == Permiso::Ninguno
                               || m_pide.permisos.contains(v.permiso);
            QString linea = QString::fromLatin1(v.nombre);
            linea += QStringLiteral("  —  ");
            linea += queHaceElVerbo(QString::fromLatin1(v.nombre));
            if (!puede)
                linea += QStringLiteral("   [")
                         + F(Txt::editor_faltaPermiso)
                               .con(QStringLiteral("permiso"),
                                    nombreDePermiso(v.permiso))
                         + QLatin1Char(']');
            fuera.append(linea);
        }
        return fuera;
    }
    for (const char* q : kDeLua) fuera.append(QString::fromLatin1(q));
    fuera.append(QStringLiteral("lemon."));
    return fuera;
}

void EditorDeMacro::abrirLaLista() {
    const QString hasta = toPlainText().left(textCursor().position());
    const bool trasLemon = hasta.endsWith(QLatin1String("lemon."))
                           || hasta.contains(QRegularExpression(
                                  QStringLiteral("lemon\\.[A-Za-z_]*$")));

    m_modelo->setStringList(loQueSeOfrece(trasLemon));

    QString prefijo;
    if (trasLemon) {
        const int punto = hasta.lastIndexOf(QLatin1Char('.'));
        prefijo = hasta.mid(punto + 1);
    } else {
        prefijo = palabraDelante();
    }
    m_lista->setCompletionPrefix(prefijo);
    if (m_lista->completionCount() == 0) {
        m_lista->popup()->hide();
        return;
    }
    m_lista->popup()->setCurrentIndex(m_lista->completionModel()->index(0, 0));

    QRect r = cursorRect();
    r.setWidth(m_lista->popup()->sizeHintForColumn(0)
               + m_lista->popup()->verticalScrollBar()->sizeHint().width() + 24);
    m_lista->complete(r);
}

void EditorDeMacro::meterLoElegido(const QString& que) {
    // De «search  —  busca…  [falta read]» se mete solo el nombre.
    QString nombre = que.section(QStringLiteral("  —  "), 0, 0).trimmed();

    QTextCursor c = textCursor();
    const QString hasta = toPlainText().left(c.position());
    static const QRegularExpression trozo(QStringLiteral("[A-Za-z_][A-Za-z0-9_.]*$"));
    const QRegularExpressionMatch m = trozo.match(hasta);
    int cuantoBorrar = 0;
    if (m.hasMatch()) {
        const QString ya = m.captured();
        const int punto = ya.lastIndexOf(QLatin1Char('.'));
        cuantoBorrar = punto >= 0 ? ya.length() - punto - 1 : ya.length();
    }
    c.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, cuantoBorrar);
    c.insertText(nombre);
    setTextCursor(c);
}

void EditorDeMacro::keyPressEvent(QKeyEvent* e) {
    if (m_lista->popup()->isVisible()) {
        switch (e->key()) {
            case Qt::Key_Enter:
            case Qt::Key_Return:
            case Qt::Key_Tab:
            case Qt::Key_Escape:
            case Qt::Key_Up:
            case Qt::Key_Down:
                e->ignore();
                return;
            default:
                break;
        }
    }

    QPlainTextEdit::keyPressEvent(e);

    // Se abre sola al escribir `lemon.`, que es cuando de verdad ayuda, y con
    // Ctrl+Espacio cuando se pide.
    const bool pedida = (e->modifiers() & Qt::ControlModifier)
                        && e->key() == Qt::Key_Space;
    const QString hasta = toPlainText().left(textCursor().position());
    if (pedida || hasta.endsWith(QLatin1String("lemon."))
        || (m_lista->popup()->isVisible() && !e->text().isEmpty()))
        abrirLaLista();
    else if (m_lista->popup()->isVisible())
        m_lista->popup()->hide();
}

}  // namespace lemon

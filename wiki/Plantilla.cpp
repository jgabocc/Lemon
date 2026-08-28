#include "Plantilla.h"

#include "Paginas.h"

namespace lemon {

namespace {

QString escapar(const QString& t) {
    QString s = t;
    s.replace(QLatin1Char('&'), QLatin1String("&amp;"));
    s.replace(QLatin1Char('<'), QLatin1String("&lt;"));
    s.replace(QLatin1Char('>'), QLatin1String("&gt;"));
    s.replace(QLatin1Char('"'), QLatin1String("&quot;"));
    return s;
}

bool enIngles(const QString& idioma) { return idioma == QLatin1String("en"); }

}  // namespace

QString Plantilla::estilo() {
    // La paleta y las proporciones de Lemon. Es la cara pública del producto.
    //
    // Las tipografías son las del sistema: las de Lemon van dentro del programa
    // como recursos de Qt, y traerlas aquí significaría o incrustarlas en el
    // HTML —que engorda cada página— o pedirlas a un servidor, que es
    // exactamente lo que no se hace.
    return QStringLiteral(R"(
:root{
  --panel:#0D130C; --vidrio:rgba(13,19,12,.88); --solido:#0D130C;
  --texto:#ECF3DF; --suave:#9CAB8C; --tenue:#6B7A5F;
  --membrana:rgba(236,243,223,.085); --filo:rgba(169,220,75,.18);
  --corteza:#23481A; --cascara:#6FAE2F; --brote:#A9DC4B; --pulpa:#F5D64E;
  --ps:#4E9BE8; --peligro:#E2603F;
  --lado:270px;
}
@media (prefers-color-scheme:light){
  :root{--panel:#FBFDF2;--vidrio:rgba(252,253,244,.92);--solido:#FBFDF2;
    --texto:#16210F;--suave:#5C6A50;--tenue:#8B9880;
    --membrana:rgba(22,33,15,.10);--filo:rgba(111,174,47,.35);
    --brote:#4E8C24;--pulpa:#C79A16;--ps:#1F6FBF}
}
*{box-sizing:border-box}
html{scroll-behavior:smooth}
body{margin:0;background:var(--panel);color:var(--texto);
  font:15px/1.65 "Segoe UI Variable","Segoe UI",system-ui,sans-serif}
code,pre,.dato{font-family:"Cascadia Mono",Consolas,ui-monospace,monospace}

.lado{position:fixed;inset:0 auto 0 0;width:var(--lado);padding:26px 20px;
  border-right:1px solid var(--membrana);overflow-y:auto;background:var(--vidrio)}
.marca{display:flex;align-items:center;gap:10px;font-size:19px;font-weight:600;
  margin-bottom:20px;text-decoration:none;color:var(--texto)}
.rodaja{width:26px;height:26px;border-radius:50%;flex:0 0 26px;
  background:radial-gradient(circle at 50% 45%,#FDEB9B 0,#F5D64E 55%,#E0B62F 72%,
    #E9F3D0 74%,#4E8C24 80%,#6FAE2F 88%,#23481A 100%)}
nav a{display:block;padding:7px 10px;border-radius:8px;color:var(--suave);
  text-decoration:none;font-size:14px}
nav a:hover{background:rgba(236,243,223,.055);color:var(--texto)}
nav a.aqui{background:rgba(169,220,75,.14);color:var(--texto);font-weight:500}

.buscar{width:100%;padding:9px 12px;border-radius:9px;margin-bottom:18px;
  background:var(--solido);color:var(--texto);
  border:1px solid var(--filo);font-size:14px;font-family:inherit}
.buscar:focus{outline:none;border-color:var(--brote)}
#resultados{margin:-10px 0 18px}
#resultados a{font-size:13px;padding:6px 10px}
#resultados .donde{color:var(--tenue);font-size:11px;text-transform:uppercase;
  letter-spacing:.12em}
#resultados .nada{color:var(--tenue);font-size:13px;padding:6px 10px}

.lenguas{display:flex;gap:6px;margin-bottom:18px}
.lenguas a{flex:1;text-align:center;padding:5px;border-radius:7px;font-size:12px;
  border:1px solid var(--membrana);color:var(--suave);text-decoration:none}
.lenguas a.aqui{border-color:var(--filo);color:var(--texto);
  background:rgba(169,220,75,.10)}

main{margin-left:var(--lado);padding:40px 40px 100px;max-width:820px}
h1,h2,h3,h4{line-height:1.25;font-weight:600;margin:1.9em 0 .6em}
h1{font-size:30px;margin-top:0}
h2{font-size:22px;padding-top:.4em;border-top:1px solid var(--membrana)}
h3{font-size:17px}
.ancla{opacity:0;margin-left:.45em;color:var(--tenue);text-decoration:none;
  font-weight:400}
h1:hover .ancla,h2:hover .ancla,h3:hover .ancla,h4:hover .ancla{opacity:1}
p{margin:0 0 1em}
a{color:var(--brote)}
strong{color:var(--texto)}
ul,ol{padding-left:1.4em;margin:0 0 1em}
li{margin-bottom:.35em}
/* Las capturas. Con el mismo vidrio y el mismo filo que la ventana de Lemon:
   una captura con borde de navegador dentro de la ayuda de Lemon canta a
   documento pegado de otro sitio. */
.captura{display:block;margin:1.4em 0;text-decoration:none;color:var(--suave)}
.captura img{display:block;width:100%;height:auto;border-radius:12px;
  border:1px solid var(--filo);background:var(--solido);
  box-shadow:0 10px 30px rgba(0,0,0,.28)}
.captura span{display:block;margin-top:.55em;font-size:13.5px;text-align:center}
.captura:hover span{color:var(--texto)}
blockquote{margin:1.2em 0;padding:12px 18px;border-left:3px solid var(--filo);
  background:rgba(169,220,75,.06);border-radius:0 9px 9px 0;color:var(--suave)}
blockquote p:last-child{margin:0}
code{background:rgba(236,243,223,.075);padding:.12em .38em;border-radius:5px;
  font-size:.88em;color:var(--pulpa)}
pre{background:var(--solido);border:1px solid var(--membrana);border-radius:11px;
  padding:16px 18px;overflow-x:auto;margin:0 0 1.3em}
pre code{background:none;padding:0;color:var(--suave);font-size:13px}
table{border-collapse:collapse;width:100%;margin:0 0 1.4em;font-size:14px;
  display:block;overflow-x:auto}
th,td{text-align:left;padding:8px 12px;border-bottom:1px solid var(--membrana);
  vertical-align:top}
th{color:var(--tenue);font-size:11px;text-transform:uppercase;
  letter-spacing:.12em;font-weight:600}
hr{border:none;border-top:1px solid var(--membrana);margin:2em 0}
.aviso{color:var(--tenue);font-size:13px;margin-top:3em;padding-top:1.4em;
  border-top:1px solid var(--membrana)}

@media (max-width:900px){
  .lado{position:static;width:auto;border-right:none;
    border-bottom:1px solid var(--membrana)}
  main{margin-left:0;padding:28px 20px 80px}
}
)");
}

QString Plantilla::guion() {
    // El buscador. No hay servidor, así que es JavaScript sobre el JSON que se
    // genera al construir: es lo mínimo que se espera de la documentación de un
    // buscador.
    return QStringLiteral(R"(
(function () {
  var caja = document.getElementById('buscar');
  var salida = document.getElementById('resultados');
  if (!caja || !salida) return;

  var idioma = document.documentElement.lang || 'en';
  // El indice lo deja puesto `buscar.js`, que se carga con la pagina. No se
  // pide nada: asi el buscador funciona igual servido que con doble clic.
  var indice = window.LEMON_INDICE || [];

  // La ayuda se busca por dentro y la wiki por fuera.
  //
  // El indice trae las paginas y, ademas, las secciones de la ayuda. En la wiki
  // buscas una pagina; en la ayuda ya estas en la unica que hay, asi que lo que
  // sirve es la seccion. Cada entrada dice a cual de los dos sitios pertenece y
  // aqui se mira solo la que toca: si se mezclaran, buscar «macro» en la ayuda
  // llevaria a la referencia del codigo, que no es de quien usa Lemon.
  var solo = document.body.getAttribute('data-solo') || '';

  // Se pliega igual que en Lemon: sin acentos y sin mayusculas, para que
  // «configuracion» encuentre «configuración».
  function plegar(t) {
    return t.normalize('NFD').replace(/[̀-ͯ]/g, '').toLowerCase();
  }

  function pintar(que) {
    var aguja = plegar(que.trim());
    salida.innerHTML = '';
    if (aguja.length < 2) return;

    var hay = 0;
    for (var i = 0; i < indice.length; i++) {
      var p = indice[i];
      if (p.lang !== idioma) continue;
      if ((p.only || '') !== solo) continue;

      var texto = plegar(p.text);
      var donde = texto.indexOf(aguja);
      var enTitulo = plegar(p.title).indexOf(aguja) >= 0;
      if (donde < 0 && !enTitulo) continue;

      var a = document.createElement('a');
      a.href = p.anchor ? '#' + p.anchor : p.id + '.html';
      var trozo = donde >= 0
        ? '…' + p.text.substr(Math.max(0, donde - 30), 90) + '…'
        : '';
      a.innerHTML = '<span class="donde">' + p.title + '</span><br>' + trozo;
      salida.appendChild(a);
      hay++;
    }
    if (!hay) {
      var nada = document.createElement('div');
      nada.className = 'nada';
      nada.textContent = idioma === 'es' ? 'Nada con ese nombre.' : 'Nothing by that name.';
      salida.appendChild(nada);
    }
  }

  caja.addEventListener('input', function () {
    pintar(caja.value);
  });
})();
)");
}

QString Plantilla::pagina(const Pagina& cual, const QList<Pagina>& todas) {
    const bool ing = enIngles(cual.idioma);

    // El menú de la izquierda, que no es el mismo para todo el mundo.
    //
    // En la wiki es la lista de páginas. En la ayuda es **el índice de la propia
    // ayuda**: quien la abre está usando Lemon, no leyendo cómo está hecho, y no
    // tiene por qué acabar en la referencia del código ni en la historia del
    // proyecto de un clic. Un documento de usuario que enseña las tripas del
    // producto deja de ser un documento de usuario.
    QString nav;
    if (cual.paraElUsuario) {
        for (const Seccion& s : cual.secciones) {
            if (s.nivel != 2) continue;
            nav += QStringLiteral("<a href=\"#%1\">%2</a>\n")
                       .arg(s.ancla, escapar(s.titulo));
        }
    } else {
        for (const Pagina& p : todas) {
            if (p.idioma != cual.idioma) continue;
            nav += QStringLiteral("<a href=\"%1.html\"%2>%3</a>\n")
                       .arg(p.id, p.id == cual.id ? QStringLiteral(" class=\"aqui\"")
                                                  : QString(),
                            escapar(p.titulo));
        }
    }

    // El selector de idioma conserva la página donde estás.
    QString lenguas;
    for (const QString& l : {QStringLiteral("en"), QStringLiteral("es")})
        lenguas += QStringLiteral("<a href=\"../%1/%2.html\"%3>%4</a>")
                       .arg(l, cual.id,
                            l == cual.idioma ? QStringLiteral(" class=\"aqui\"")
                                             : QString(),
                            l == QStringLiteral("en") ? QStringLiteral("English")
                                                      : QStringLiteral("Español"));

    QString html;
    html += QStringLiteral("<!doctype html>\n<html lang=\"%1\">\n<head>\n")
                .arg(cual.idioma);
    html += QStringLiteral("<meta charset=\"utf-8\">\n");
    html += QStringLiteral(
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n");
    html += QStringLiteral("<title>%1 · Lemon</title>\n").arg(escapar(cual.titulo));
    html += QStringLiteral("<link rel=\"stylesheet\" href=\"../wiki.css\">\n");
    // El cuerpo dice si esto es la ayuda: el buscador lo mira para saber
    // que ahi solo se busca dentro de ella.
    html += cual.paraElUsuario
                ? QStringLiteral("</head>\n<body data-solo=\"%1\">\n").arg(cual.id)
                : QStringLiteral("</head>\n<body>\n");

    html += QStringLiteral("<div class=\"lado\">\n");
    // En la ayuda la marca **no es un enlace**: llevaba a la portada de la
    // wiki, que es de dentro.
    if (cual.paraElUsuario) {
        html += QStringLiteral("<span class=\"marca\"><span class=\"rodaja\">"
                               "</span>Lemon</span>\n");
    } else {
        html += QStringLiteral(
                    "<a class=\"marca\" href=\"../%1/what-is.html\"><span class=\"rodaja\">"
                    "</span>Lemon</a>\n").arg(cual.idioma);
    }
    html += QStringLiteral("<div class=\"lenguas\">%1</div>\n").arg(lenguas);
    html += QStringLiteral(
                "<input id=\"buscar\" class=\"buscar\" type=\"search\" "
                "placeholder=\"%1\" autocomplete=\"off\">\n")
                .arg(cual.paraElUsuario
                         ? (ing ? QStringLiteral("Search this guide")
                                : QStringLiteral("Buscar en esta guía"))
                         : (ing ? QStringLiteral("Search the docs")
                                : QStringLiteral("Buscar en la documentación")));
    html += QStringLiteral("<div id=\"resultados\"></div>\n");
    html += QStringLiteral("<nav>\n%1</nav>\n</div>\n").arg(nav);

    html += QStringLiteral("<main>\n") + cual.html;
    // El pie de la ayuda no habla del repositorio.
    //
    // El de la wiki dice con qué orden se genera y dónde vive el texto,
    // que es justo lo que le interesa a quien tiene el código delante y
    // justo lo que no significa nada para quien solo usa Lemon.
    html += QStringLiteral("<p class=\"aviso\">%1</p>\n")
                .arg(cual.paraElUsuario
                         ? (ing ? QStringLiteral(
                                      "This guide is on your own disk. It opens "
                                      "without internet and nothing on it is sent "
                                      "anywhere. It comes with the version of Lemon "
                                      "you have installed.")
                                : QStringLiteral(
                                      "Esta guía está en tu propio disco. Se abre "
                                      "sin internet y nada de lo que hay en ella "
                                      "sale a ninguna parte. Viene con la versión de "
                                      "Lemon que tengas instalada."))
                         : (ing ? QStringLiteral(
                                      "Generated from the repository with "
                                      "<code>build.ps1 -Wiki</code>. The text lives in "
                                      "Markdown, next to the code: a documentation "
                                      "change travels in the same commit as the "
                                      "change it documents.")
                                : QStringLiteral(
                                      "Generada del repositorio con "
                                      "<code>build.ps1 -Wiki</code>. El texto vive en "
                                      "Markdown, junto al código: un cambio de "
                                      "documentación viaja en el mismo commit que el "
                                      "cambio que documenta.")));
    html += QStringLiteral("</main>\n");
    html += QStringLiteral("<script src=\"../buscar.js\"></script>\n");
    html += QStringLiteral("<script src=\"../wiki.js\"></script>\n");
    html += QStringLiteral("</body>\n</html>\n");
    return html;
}

QString Plantilla::portada() {
    // Manda a la lengua del navegador, y a la de referencia si no es ninguna de
    // las dos. Sin JavaScript de por medio: una redirección de las de siempre.
    return QStringLiteral(R"(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta http-equiv="refresh" content="0; url=en/what-is.html">
<title>Lemon</title>
</head>
<body>
<p><a href="en/what-is.html">Lemon — documentation</a></p>
<p><a href="es/what-is.html">Lemon — documentación</a></p>
</body>
</html>
)");
}

}  // namespace lemon

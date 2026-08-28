#include "GuionDeBusqueda.h"

namespace lemon {

const char* guionDeBusqueda() {
    return R"JS(
(function () {
  var A = window.__lemon || (window.__lemon = {});

  // La raiz de la busqueda. `document` casi siempre; un `contentDocument`
  // cuando alguien entro en un marco con `web.frame`.
  A.raiz = A.raiz || document;

  A.limpio = function (s) { return (s || '').replace(/\s+/g, ' ').trim(); };

  A.esc = function (s) { return String(s).replace(/(["\\])/g, '\\$1'); };

  A.css = function (raiz, sel) {
    try { return Array.prototype.slice.call(raiz.querySelectorAll(sel)); }
    catch (e) { return []; }
  };

  A.xpath = function (raiz, expr) {
    var doc = raiz.ownerDocument || raiz;
    var salida = [];
    try {
      var r = doc.evaluate(expr, raiz, null, XPathResult.ORDERED_NODE_SNAPSHOT_TYPE, null);
      for (var i = 0; i < r.snapshotLength; i++) salida.push(r.snapshotItem(i));
    } catch (e) { return []; }
    return salida;
  };

  // Por texto, y **solo los mas profundos**.
  //
  // El body contiene el texto «Guardar», y su div, y su form, y el boton.
  // Devolverlos todos y quedarse con el primero es hacer clic en el body, que
  // es el fallo mas visible que puede tener un buscador por texto.
  A.porTexto = function (raiz, que, exacto) {
    var buscado = A.limpio(que);
    var todos = A.css(raiz, '*');
    var casan = todos.filter(function (e) {
      var t = A.limpio(e.textContent);
      return exacto ? t === buscado : t.indexOf(buscado) >= 0;
    });
    return casan.filter(function (e) {
      return !casan.some(function (o) { return o !== e && e.contains(o); });
    });
  };

  // Por su etiqueta, que es lo que ve el usuario y lo que dice un caso de
  // prueba. Tres formas, porque los formularios de verdad usan las tres.
  A.porEtiqueta = function (raiz, que) {
    var buscado = A.limpio(que);
    var salida = [];
    A.css(raiz, 'label').forEach(function (l) {
      if (A.limpio(l.textContent) !== buscado) return;
      if (l.control) { salida.push(l.control); return; }
      var para = l.getAttribute('for');
      if (para) {
        var e = (l.ownerDocument || document).getElementById(para);
        if (e) { salida.push(e); return; }
      }
      var dentro = l.querySelector('input,select,textarea,button');
      if (dentro) salida.push(dentro);
    });
    A.css(raiz, '[aria-label]').forEach(function (e) {
      if (A.limpio(e.getAttribute('aria-label')) === buscado) salida.push(e);
    });
    return salida.filter(function (e, i, a) { return a.indexOf(e) === i; });
  };

  A.unTramo = function (raiz, tramo, attr) {
    var q = tramo.what;
    switch (tramo.how) {
      case 'css':    return A.css(raiz, q);
      case 'id':     return A.css(raiz, '[id="' + A.esc(q) + '"]');
      case 'class':  return A.css(raiz, '[class~="' + A.esc(q) + '"]');
      case 'name':   return A.css(raiz, '[name="' + A.esc(q) + '"]');
      case 'testid': return A.css(raiz, '[' + attr + '="' + A.esc(q) + '"]');
      case 'xpath':  return A.xpath(raiz, q);
      case 'text':   return A.porTexto(raiz, q, true);
      case 'text_contains': return A.porTexto(raiz, q, false);
      case 'label':  return A.porEtiqueta(raiz, q);
      case 'attr':
        // Puede venir entero —`[role=dialog]`, de la forma— o en dos trozos
        // —`role=dialog`, del prefijo—. Las dos formas dicen lo mismo.
        if (q.charAt(0) === '[') return A.css(raiz, q);
        var corte = q.indexOf('=');
        if (corte < 0) return A.css(raiz, '[' + q + ']');
        return A.css(raiz, '[' + q.slice(0, corte).trim() + '="'
                     + A.esc(q.slice(corte + 1).trim().replace(/^["']|["']$/g, '')) + '"]');
    }
    return [];
  };

  A.buscar = function (plan) {
    var actuales = [A.raiz];
    for (var i = 0; i < plan.hops.length; i++) {
      var siguiente = [];
      for (var j = 0; j < actuales.length; j++) {
        var unos = A.unTramo(actuales[j], plan.hops[i], plan.attr);
        for (var k = 0; k < unos.length; k++)
          if (siguiente.indexOf(unos[k]) < 0) siguiente.push(unos[k]);
      }
      actuales = siguiente;
      if (!actuales.length) return [];
    }
    if (plan.nth) {
      var uno = actuales[plan.nth - 1];
      return uno ? [uno] : [];
    }
    return actuales;
  };

  // Que se vea de verdad. Un elemento con `display:none` esta en el DOM y no
  // existe para quien mira la pantalla, y una prueba que hace clic en el se
  // cree que probo algo.
  A.seVe = function (e) {
    if (!e || !e.getClientRects) return false;
    if (!e.getClientRects().length) return false;
    var s = (e.ownerDocument.defaultView || window).getComputedStyle(e);
    if (!s) return false;
    return s.visibility !== 'hidden' && s.display !== 'none' && s.opacity !== '0';
  };

  A.texto = function (e) {
    if (e.tagName === 'INPUT' || e.tagName === 'TEXTAREA') return e.value || '';
    return A.limpio(e.innerText !== undefined ? e.innerText : e.textContent);
  };

  // Las opciones de un desplegable. Sirve para elegir y **para verificar el
  // contenido**, que es un caso de prueba en si mismo: que esten los 24
  // estados, que no aparezca el pais dado de baja, que el orden sea el bueno.
  A.opcionesDe = function (e) {
    return Array.prototype.slice.call(e.options || []).map(function (o) {
      return { value: o.value, text: A.limpio(o.text), selected: !!o.selected };
    });
  };

  A.avisar = function (e) {
    e.dispatchEvent(new Event('input', { bubbles: true }));
    e.dispatchEvent(new Event('change', { bubbles: true }));
  };

  // La unica puerta desde C++. Devuelve siempre `n` —cuantos casaron— porque
  // el verbo necesita distinguir «ninguno» de «varios» de «uno», y esa
  // distincion es la mitad de los mensajes de error utiles.
  A.op = function (planJson, que, argJson) {
    var plan = JSON.parse(planJson);
    var arg = argJson ? JSON.parse(argJson) : null;
    var casan = A.buscar(plan);
    var r = { n: casan.length };
    var e = casan[0];

    if (que === 'count' || que === 'exists') return r;

    if (que === 'all_text') {
      r.lista = casan.map(A.texto);
      return r;
    }
    if (que === 'visible') {
      r.si = !!(e && A.seVe(e));
      return r;
    }
    // Y a partir de aqui todo necesita uno. Que el verbo decida que hacer con
    // el cero o con el tres: aqui solo se dice cuantos habia.
    if (!e) return r;

    switch (que) {
      case 'text':  r.valor = A.texto(e); return r;
      case 'value': r.valor = e.value !== undefined ? e.value : ''; return r;
      case 'attr':  r.valor = e.getAttribute(arg.nombre); r.hay = e.hasAttribute(arg.nombre); return r;
      case 'usable':
        r.si = A.seVe(e) && !e.disabled;
        return r;
      case 'focus':
        try { e.focus(); r.ok = true; } catch (x) { r.ok = false; }
        return r;
      case 'clear':
        if (e.value !== undefined) { e.value = ''; A.avisar(e); r.ok = true; }
        return r;
      case 'check':
        if (e.checked !== undefined && e.checked !== arg.si) { e.click(); }
        r.si = !!e.checked;
        return r;
      case 'scroll_to':
        e.scrollIntoView({ block: 'center', inline: 'center' });
        r.ok = true;
        return r;
      case 'box': {
        // El centro, en coordenadas de la ventana. Es lo que el raton necesita,
        // y por eso se desplaza a la vista antes: un clic fuera de pantalla no
        // le llega a nadie.
        e.scrollIntoView({ block: 'center', inline: 'center' });
        var c = e.getBoundingClientRect();
        r.x = c.left + c.width / 2;
        r.y = c.top + c.height / 2;
        r.ancho = c.width;
        r.alto = c.height;
        r.si = A.seVe(e);
        return r;
      }
      case 'options':
        r.lista = A.opcionesDe(e);
        r.esSelect = (e.tagName === 'SELECT');
        return r;
      case 'selected':
        r.lista = A.opcionesDe(e).filter(function (o) { return o.selected; });
        r.esSelect = (e.tagName === 'SELECT');
        return r;
      case 'select': {
        // Un desplegable que no es un `<select>` **no se adivina**. Hoy casi
        // todos se dibujan con div y lista, y hacer aqui algo raro en silencio
        // es peor que decir que se use `click`, que es lo que haria una persona.
        r.esSelect = (e.tagName === 'SELECT');
        if (!r.esSelect) return r;
        var todas = A.opcionesDe(e);
        r.habia = todas.map(function (o) { return arg.por === 'text' ? o.text : o.value; });
        var cuales = arg.valores || [arg.valor];
        var puestas = 0;
        for (var i = 0; i < e.options.length; i++) {
          var o = e.options[i];
          var suyo = arg.por === 'text' ? A.limpio(o.text)
                   : arg.por === 'index' ? String(i + 1)
                   : o.value;
          var lo = cuales.indexOf(suyo) >= 0;
          if (arg.quitando) { if (lo && o.selected) { o.selected = false; puestas++; } }
          else if (lo) { o.selected = true; puestas++; }
          else if (!e.multiple) { o.selected = false; }
        }
        r.puestas = puestas;
        if (puestas) A.avisar(e);
        return r;
      }
    }
    return r;
  };

  // Entrar en un marco y salir. Solo del mismo origen: uno de otro origen no
  // deja mirar dentro, y aqui se dice en vez de devolver una lista vacia que
  // parece «no esta».
  A.entrarEnMarco = function (planJson) {
    var casan = A.buscar(JSON.parse(planJson));
    if (!casan.length) return { n: 0 };
    var d = null;
    try { d = casan[0].contentDocument; } catch (x) { d = null; }
    if (!d) return { n: casan.length, ajeno: true };
    A.raiz = d;
    return { n: casan.length, ok: true };
  };
  A.salirDelMarco = function () { A.raiz = document; return { ok: true }; };

  return true;
})()
)JS";
}

const char* guionDelAyudante() {
    return R"JS(
(function () {
  var A = window.__lemonAyudante || (window.__lemonAyudante = {});
  if (A.puesto) return true;
  A.puesto = true;
  A.ultimo = null;

  var limpio = function (s) { return (s || '').replace(/\s+/g, ' ').trim(); };

  // La etiqueta que nombra a un campo: por `for`, por envolverlo, o por el
  // `aria-label`. Las tres formas existen en formularios de verdad.
  var laEtiquetaDe = function (e) {
    if (e.labels && e.labels.length) return limpio(e.labels[0].textContent);
    var envolvente = e.closest ? e.closest('label') : null;
    if (envolvente) return limpio(envolvente.textContent);
    return '';
  };

  var fichaDe = function (e, attr) {
    var texto = limpio(e.innerText !== undefined ? e.innerText : e.textContent);
    var clases = (e.className && e.className.split)
        ? e.className.split(/\s+/).filter(function (c) { return c; })
        : [];

    // Cuantos hay como el. Es lo que separa un selector que sirve de uno que
    // hay que acompanar con `nth`, y sin este numero la sugerencia seria una
    // apuesta.
    var conEseTexto = 0;
    if (texto) {
      var todos = document.querySelectorAll(e.tagName);
      for (var i = 0; i < todos.length; i++) {
        var t = limpio(todos[i].innerText !== undefined ? todos[i].innerText
                                                        : todos[i].textContent);
        if (t === texto) conEseTexto++;
      }
    }
    var conEsaClase = 0;
    if (clases.length) {
      try { conEsaClase = document.querySelectorAll('.' + clases[0]).length; }
      catch (x) { conEsaClase = 0; }
    }

    return {
      tag: e.tagName ? e.tagName.toLowerCase() : '',
      testid: e.getAttribute ? (e.getAttribute(attr) || '') : '',
      id: e.id || '',
      name: e.getAttribute ? (e.getAttribute('name') || '') : '',
      aria: e.getAttribute ? (e.getAttribute('aria-label') || '') : '',
      role: e.getAttribute ? (e.getAttribute('role') || '') : '',
      text: texto,
      label: laEtiquetaDe(e),
      classes: clases,
      sameText: conEseTexto || 1,
      sameClass: conEsaClase || 1
    };
  };

  // En captura y parando el clic: si el clic siguiera, la pagina navegaria y
  // quien esta senalando perderia lo que acababa de senalar.
  document.addEventListener('click', function (ev) {
    A.ultimo = fichaDe(ev.target, A.attr || 'data-testid');
    ev.preventDefault();
    ev.stopPropagation();
  }, true);

  A.recoger = function () { var u = A.ultimo; A.ultimo = null; return u; };
  return true;
})()
)JS";
}

}  // namespace lemon

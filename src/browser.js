const SyphaxBrowser = {
    $Sw__deps: ['$UTF8ToString', '$stringToNewUTF8', 'free', 'sw_client_check'],
    $Sw: {
        INVALID: 1, MISSING: 2, STALE: 3, BUSY: 4, UNSUPPORTED: 5, DENIED: 6,
        LIMIT: 7, NETWORK: 8, TIMEOUT: 9, HTTP: 10, CONTENT: 11,
        next: 2,
        init() {
            if (this.nodes) return;
            this.nodes = new Map([[1, document]]);
            this.ids = new WeakMap([[document, 1]]);
            this.handles = new Map();
            this.widgets = new Map();
            this.loads = new Map();
            this.scopes = new Map();
            this.sources = new WeakMap();
            this.clean = new WeakMap();
            this.dialogs = new WeakMap();
            this.delays = new WeakMap();
            this.headers = new Map();
            this.observer = new MutationObserver(records => {
                for (const record of records) {
                    for (const node of record.removedNodes) {
                        if (!node.isConnected) this.release(node);
                    }
                }
            });
            this.observer.observe(document, { childList: true, subtree: true });
        },
        fail(error) { throw error; },
        error(e) {
            if (typeof e === 'number') return e;
            if (e.name === 'NotAllowedError' || e.name === 'SecurityError') return this.DENIED;
            if (e.name === 'NotSupportedError') return this.UNSUPPORTED;
            if (e.name === 'QuotaExceededError') return this.LIMIT;
            if (e.name === 'NotFoundError') return this.MISSING;
            if (e.name === 'InvalidStateError') return this.BUSY;
            return this.INVALID;
        },
        check(fn) { return _sw_client_check(this.run(fn)); },
        run(fn) {
            this.init();
            try { return fn() ?? 1; }
            catch (e) {
                if (typeof e !== 'number' && !(e instanceof DOMException) &&
                    !(e instanceof TypeError) && !(e instanceof RangeError) && !(e instanceof SyntaxError)) throw e;
                return -this.error(e);
            }
        },
        alloc() {
            if (this.next > 2147483647) this.fail(this.LIMIT);
            return this.next++;
        },
        node(id, type = Element) {
            const node = this.nodes.get(id);
            if (!node) this.fail(id ? this.STALE : this.INVALID);
            if (!(node instanceof type)) this.fail(this.INVALID);
            return node;
        },
        id(node) {
            if (!node) this.fail(this.MISSING);
            if (this.ids.has(node)) return this.ids.get(node);
            const id = this.alloc();
            this.ids.set(node, id);
            this.nodes.set(id, node);
            return id;
        },
        task(stop, owner = null) {
            const id = this.alloc();
            this.handles.set(id, {stop, owner});
            return id;
        },
        cancel(id) {
            const entry = this.handles.get(id);
            if (!entry) return false;
            this.handles.delete(id);
            entry.stop();
            return true;
        },
        release(root) {
            if (!root || root.nodeType === Node.TEXT_NODE) return;
            for (const [id, job] of [...this.handles]) {
                if ((job.owner && root.contains(job.owner)) || (job.target && root.contains(job.target))) this.cancel(id);
            }
            for (const [node, widget] of [...this.widgets]) {
                if (root.contains(node) && this.widgets.get(node) === widget) this.drop(node);
            }
            const forget = node => {
                const id = this.ids.get(node);
                if (id && id !== 1) {
                    this.nodes.delete(id);
                    this.ids.delete(node);
                }
            };
            forget(root);
            if (root.querySelectorAll) root.querySelectorAll('*').forEach(forget);
        },
        drop(node) {
            const widget = this.widgets.get(node);
            if (!widget) return;
            this.widgets.delete(node);
            if (widget.frame) cancelAnimationFrame(widget.frame);
            widget.destroy();
        },
        invalidate(node) {
            const widget = this.widgets.get(node);
            if (!widget) this.fail(this.MISSING);
            if (!widget.frame) widget.frame = requestAnimationFrame(() => {
                widget.frame = 0;
                if (this.widgets.get(node) === widget) this.run(() => widget.refresh());
            });
        },
        delay(owner, key, ms, fn, finish) {
            if (!this.delays.has(owner)) this.delays.set(owner, new Map());
            const jobs = this.delays.get(owner);
            this.cancel(jobs.get(key));
            const id = this.task(() => {
                clearTimeout(timer);
                jobs.delete(key);
                finish?.();
            }, owner);
            jobs.set(key, id);
            const timer = setTimeout(() => { if (this.cancel(id)) fn(); }, ms);
            return id;
        },
        replaceNode(node, replacement) {
            if (!node.parentNode) this.fail(this.MISSING);
            node.replaceWith(replacement);
            if (node !== replacement && !node.isConnected) this.release(node);
        },
        replace(parent, content) {
            const old = [...parent.children];
            if (content) parent.replaceChildren(content);
            else parent.replaceChildren();
            for (const child of old) if (!parent.contains(child)) this.release(child);
        },
        text(ptr) {
            if (!ptr) this.fail(this.INVALID);
            return UTF8ToString(ptr);
        },
        required(ptr) {
            return this.text(ptr) || this.fail(this.INVALID);
        },
        string(value) {
            if (value == null) this.fail(this.MISSING);
            return stringToNewUTF8(String(value)) || this.fail(this.LIMIT);
        },
        bytes(ptr, size) {
            if (size < 0 || ptr < 0 || ptr + size > HEAPU8.length) this.fail(this.LIMIT);
            return HEAPU8.slice(ptr, ptr + size);
        },
        formProperty(form, property) {
            return Reflect.get(HTMLFormElement.prototype, property, form);
        },
        query(url, name, value) {
            if (value) url.searchParams.set(this.required(name), this.text(value));
            else url.searchParams.delete(this.required(name));
            return url.href;
        },
        url(value, local = false) {
            const url = new URL(value, document.baseURI);
            if (!['http:', 'https:'].includes(url.protocol) || url.username || url.password ||
                (local && url.origin !== location.origin)) this.fail(this.DENIED);
            return url;
        }
    },

    sw_valid: id => Sw.check(() => { Sw.node(id, Node); }),
    sw_bind: (owner, handle) => Sw.check(() => {
        const task = Sw.handles.get(handle);
        if (!task) Sw.fail(Sw.STALE);
        task.owner = Sw.node(owner, Node);
    }),
    sw_cancel: id => Sw.check(() => { if (!Sw.cancel(id)) Sw.fail(Sw.STALE); }),
    sw_refresh: id => Sw.check(() => {
        const widget = Sw.widgets.get(Sw.node(id, Node));
        if (!widget) Sw.fail(Sw.MISSING);
        if (widget.frame) cancelAnimationFrame(widget.frame);
        widget.frame = 0;
        return widget.refresh();
    }),
    sw_unmount: id => Sw.check(() => Sw.release(Sw.node(id, Node))),
    sw_component_mount__deps: ['sw_client_component', 'sw_client_destroy'],
    sw_component_mount: (id, mount, update, destroy, ctx) => Sw.run(() => {
        const root = Sw.node(id, Node);
        if (Sw.widgets.has(root)) Sw.fail(Sw.BUSY);
        let busy = false;
        const call = fn => {
            if (busy) Sw.fail(Sw.BUSY);
            busy = true;
            try {
                if (fn && !_sw_client_component(fn, id, ctx)) Sw.fail(Sw.CONTENT);
                if (!Sw.handles.has(handle)) Sw.fail(Sw.STALE);
                return 1;
            } finally { busy = false; }
        };
        const handle = Sw.task(() => {
            if (Sw.widgets.get(root) === widget) Sw.drop(root);
        }, root);
        const widget = {
            kind: 'component', refresh: () => call(update),
            destroy() {
                Sw.handles.delete(handle);
                if (destroy) _sw_client_destroy(destroy, id, ctx);
            }
        };
        Sw.widgets.set(root, widget);
        try { call(mount); }
        catch (e) { Sw.cancel(handle); throw e; }
        return handle;
    }),
    sw_invalidate: id => Sw.check(() => Sw.invalidate(Sw.node(id, Node))),
    sw_visit_nodes__deps: ['sw_client_visit'],
    sw_visit_nodes: (id, selector, fn, ctx) => Sw.run(() => {
        const root = Sw.node(id, Node);
        let count = 0;
        for (const node of root.querySelectorAll(Sw.required(selector))) {
            if (!root.contains(node)) continue;
            if (!_sw_client_visit(fn, Sw.id(node), count++, ctx) || !Sw.nodes.has(id)) break;
        }
        return count;
    }),
    sw_matches: (id, css) => Sw.check(() => +Sw.node(id).matches(Sw.required(css))),
    sw_contains: (id, node) => Sw.check(() => +Sw.node(id, Node).contains(Sw.node(node, Node))),
    sw_parent: id => Sw.check(() => Sw.id(Sw.node(id, Node).parentNode)),
    sw_child: (id, index) => Sw.check(() => Sw.id(Sw.node(id, Node).children[index])),
    sw_clone: (id, deep) => Sw.check(() => {
        const node = Sw.node(id, Node);
        if (node === document) Sw.fail(Sw.INVALID);
        return Sw.id(node.cloneNode(!!deep));
    }),
    sw_create_ns: (uri, tag) => Sw.check(() => Sw.id(document.createElementNS(Sw.required(uri), Sw.required(tag)))),
    sw_insert_before: (parent, child, before) => Sw.check(() => {
        const node = Sw.node(parent, Node);
        if (node === document) Sw.fail(Sw.INVALID);
        node.insertBefore(Sw.node(child, Node), before ? Sw.node(before, Node) : null);
    }),
    sw_replace: (id, child) => Sw.check(() => Sw.replaceNode(Sw.node(id), Sw.node(child, Node))),
    sw_read_text: id => Sw.run(() => Sw.string(Sw.node(id, Node).textContent)),
    sw_set_hidden: (id, hidden) => Sw.check(() => { Sw.node(id).toggleAttribute('hidden', !!hidden); }),
    sw_scroll_into_view: (id, smooth) => Sw.check(() => { Sw.node(id).scrollIntoView({behavior: smooth ? 'smooth' : 'instant', block: 'nearest'}); }),
    sw_active_element: () => Sw.check(() => Sw.id(document.activeElement)),
    sw_find_node: (root, selector, closest) => Sw.run(() => {
        const node = Sw.node(root, closest ? Element : Node);
        const css = Sw.required(selector);
        return Sw.id(closest ? node.closest(css) : node.querySelector(css));
    }),
    sw_create_node: tag => Sw.run(() => Sw.id(tag ? document.createElement(Sw.required(tag)) : document.createDocumentFragment())),
    sw_append_node: (parent, child, replace) => Sw.run(() => {
        const root = Sw.node(parent, Node);
        if (root === document) Sw.fail(Sw.INVALID);
        const node = child || !replace ? Sw.node(child, Node) : null;
        if (replace) Sw.replace(root, node);
        else root.append(node);
    }),
    sw_append_template: (parent, id) => Sw.check(() => {
        const root = Sw.node(parent, Node);
        const name = Sw.required(id);
        const template = document.getElementById(name.startsWith('#') ? name.slice(1) : name);
        if (!(template instanceof HTMLTemplateElement)) Sw.fail(Sw.MISSING);
        const clone = document.importNode(template.content, true);
        const first = clone.firstElementChild;
        if (!first) Sw.fail(Sw.CONTENT);
        root.append(clone);
        return Sw.id(first);
    }),
    sw_remove: id => Sw.check(() => {
        const node = Sw.node(id, Node);
        if (node === document) Sw.fail(Sw.INVALID);
        if (node.parentNode) node.parentNode.removeChild(node);
        Sw.release(node);
    }),
    sw_read_value: id => Sw.run(() => {
        const node = Sw.node(id);
        if (!('value' in node)) Sw.fail(Sw.INVALID);
        return Sw.string(node.value);
    }),
    sw_set_value: (id, value) => Sw.check(() => {
        const node = Sw.node(id);
        if (!('value' in node)) Sw.fail(Sw.INVALID);
        node.value = Sw.text(value);
    }),
    sw_set_text: (id, value) => Sw.check(() => Sw.replace(Sw.node(id), document.createTextNode(Sw.text(value)))),
    sw_read_attr: (id, name) => Sw.run(() => Sw.string(Sw.node(id).getAttribute(Sw.required(name)))),
    sw_write_attr: (id, name, value) => Sw.run(() => {
        const node = Sw.node(id);
        const attr = Sw.required(name);
        if (value) node.setAttribute(attr, Sw.text(value));
        else node.removeAttribute(attr);
    }),
    sw_update_class: (id, name, enabled) => Sw.run(() => {
        const classes = Sw.node(id).classList;
        if (enabled < 0) classes.toggle(Sw.required(name));
        else classes.toggle(Sw.required(name), !!enabled);
    }),
    sw_set_style: (id, property, value) => Sw.check(() => {
        const style = Sw.node(id).style;
        if (value) style.setProperty(Sw.required(property), Sw.text(value));
        else style.removeProperty(Sw.required(property));
    }),
    sw_measure_bounds: (id, x, y, width, height) => Sw.run(() => {
        const box = Sw.node(id).getBoundingClientRect();
        HEAPF64[x >> 3] = box.x;
        HEAPF64[y >> 3] = box.y;
        HEAPF64[width >> 3] = box.width;
        HEAPF64[height >> 3] = box.height;
    }),

    sw_listen_event__deps: ['sw_client_event'],
    sw_listen_event: (id, type, selector, capture, passive, once, fn, ctx) => Sw.run(() => {
        const root = Sw.node(id, Node);
        const event = Sw.required(type);
        const css = selector && Sw.text(selector);
        if (css) document.documentElement.matches(css);
        if (capture < 0) capture = ['focus', 'blur', 'load', 'error', 'scroll', 'invalid', 'mouseenter', 'mouseleave'].includes(event);
        const source = root === document && ['popstate', 'hashchange', 'resize', 'online', 'offline', 'storage', 'pagehide', 'pageshow'].includes(event) ? window : root;
        const listener = e => {
            const target = e.target instanceof Node ? e.target : document;
            const current = css ? target.closest?.(css) : root;
            if (!current || (css && !root.contains(current))) return;
            if (once) Sw.cancel(handle);
            const args = [e.type, e.key || '', current.id || '', e.code || ''].map(s => Sw.string(s));
            try {
                const handled = _sw_client_event(fn, ctx, args[0], Sw.id(target), Sw.id(current), args[1], args[2],
                    e.clientX || 0, e.clientY || 0, e.movementX ?? e.deltaX ?? 0, e.movementY ?? e.deltaY ?? 0,
                    e.pointerId ?? -1, e.button ?? -1, !!e.shiftKey, !!e.ctrlKey, !!e.altKey, !!e.metaKey,
                    e.relatedTarget instanceof Node ? Sw.id(e.relatedTarget) : 0, e.submitter ? Sw.id(e.submitter) : 0,
                    args[3], !!e.repeat, !!e.isComposing);
                if (handled && e.cancelable && !passive) e.preventDefault();
            } finally { args.forEach(p => _free(p)); }
        };
        const handle = Sw.task(() => source.removeEventListener(event, listener, !!capture), root);
        source.addEventListener(event, listener, {capture: !!capture, passive: !!passive});
        return handle;
    }),
    sw_emit: (id, type, bubbles) => Sw.check(() => {
        Sw.node(id, Node).dispatchEvent(new CustomEvent(Sw.required(type), {bubbles: !!bubbles, cancelable: true}));
    }),
    sw_capture_pointer: (id, pointer, capture) => Sw.check(() => {
        const node = Sw.node(id);
        if (capture) node.setPointerCapture(pointer);
        else node.releasePointerCapture(pointer);
    }),
    sw_focus: id => Sw.check(() => {
        const node = Sw.node(id);
        node.focus();
        if (document.activeElement !== node) Sw.fail(Sw.DENIED);
    }),
    sw_field: (id, name) => Sw.check(() => {
        const field = Sw.formProperty(Sw.node(id, HTMLFormElement), 'elements').namedItem(Sw.required(name));
        return Sw.id(field instanceof RadioNodeList ? [...field].find(el => el.checked) || field[0] : field);
    }),
    sw_submit: (id, submitter) => Sw.check(() => {
        const form = Sw.node(id, HTMLFormElement);
        HTMLFormElement.prototype.requestSubmit.call(form, submitter ? Sw.node(submitter) : undefined);
    }),
    sw_reset: id => Sw.check(() => HTMLFormElement.prototype.reset.call(Sw.node(id, HTMLFormElement))),
    sw_validate: id => Sw.check(() => +HTMLFormElement.prototype.reportValidity.call(Sw.node(id, HTMLFormElement))),
    sw_field_error: (id, message) => Sw.check(() => Sw.node(id).setCustomValidity(message ? Sw.text(message) : '')),
    sw_field_checked: (id, value) => Sw.run(() => {
        const input = Sw.node(id, HTMLInputElement);
        if (!['checkbox', 'radio'].includes(input.type)) Sw.fail(Sw.INVALID);
        if (value < 0) return +input.checked;
        input.checked = !!value;
    }),
    sw_set_disabled: (id, value) => Sw.check(() => {
        const field = Sw.node(id);
        if (!('disabled' in field)) Sw.fail(Sw.INVALID);
        field.disabled = !!value;
    }),
    sw_form_dirty: (id, mark) => Sw.run(() => {
        const form = Sw.node(id, HTMLFormElement);
        const baseline = Sw.clean.get(form);
        const current = new Map();
        let dirty = false;
        for (const field of Sw.formProperty(form, 'elements')) {
            if (field instanceof HTMLSelectElement) {
                const selected = [...field.options].filter(o => o.defaultSelected);
                const initial = field.multiple ? selected : [selected.at(-1) || (field.size <= 1 && [...field.options].find(o => !o.disabled))];
                for (const o of field.options) {
                    current.set(o, o.selected);
                    if (o.selected !== (baseline?.get(o) ?? initial.includes(o))) dirty = true;
                }
            } else if (field instanceof HTMLInputElement || field instanceof HTMLTextAreaElement) {
                const checked = ['checkbox', 'radio'].includes(field.type);
                const value = checked ? field.checked : field.type === 'file' ? field.files[0] || '' : field.value;
                current.set(field, value);
                if (value !== (baseline?.get(field) ?? (checked ? field.defaultChecked : field.defaultValue))) dirty = true;
            }
        }
        if (mark) Sw.clean.set(form, current);
        else return +(dirty || (baseline && (current.size !== baseline.size || [...baseline.keys()].some(k => !current.has(k)))) || false);
    }),
    sw_picker: id => Sw.check(() => {
        const node = Sw.node(id);
        if (node.hasAttribute?.('data-picker')) {
            const widget = Sw.widgets.get(node);
            if (!widget || widget.kind !== 'picker') Sw.fail(Sw.MISSING);
            widget.open();
            return;
        }
        if (!node.showPicker) Sw.fail(Sw.UNSUPPORTED);
        node.showPicker();
    }),
    sw_toggle_open: (id, open, modal) => Sw.run(() => {
        const node = Sw.node(id, modal ? HTMLDialogElement : Element);
        if (node instanceof HTMLDialogElement || node instanceof HTMLDetailsElement) {
            if (open < 0) return +node.open;
            if (node instanceof HTMLDetailsElement) node.open = !!open;
            else if (open) node.showModal();
            else node.close();
        } else if (node.hasAttribute('popover')) {
            if (!node.togglePopover) Sw.fail(Sw.UNSUPPORTED);
            if (open < 0) return +node.matches(':popover-open');
            node.togglePopover(!!open);
        } else Sw.fail(Sw.INVALID);
    }),
    sw_dialog_confirm__deps: ['sw_client_confirm'],
    sw_dialog_confirm: (id, done, ctx) => Sw.run(() => {
        const dialog = Sw.node(id, HTMLDialogElement);
        if (dialog.open || Sw.dialogs.has(dialog)) Sw.fail(Sw.BUSY);
        dialog.returnValue = '';
        dialog.showModal();
        const close = () => {
            if (dialog.open) return;
            const accepted = ['ok', 'yes', 'accept', 'confirm', 'true', '1'].includes(dialog.returnValue);
            if (Sw.cancel(handle)) _sw_client_confirm(done, accepted, ctx);
        };
        const handle = Sw.task(() => {
            dialog.removeEventListener('close', close);
            Sw.dialogs.delete(dialog);
            if (dialog.open) dialog.close();
        }, dialog);
        Sw.dialogs.set(dialog, handle);
        dialog.addEventListener('close', close);
        return handle;
    }),
    sw_notify: (message, duration) => Sw.check(() => {
        if (duration < 0) Sw.fail(Sw.LIMIT);
        const text = Sw.text(message);
        const output = document.createElement('output');
        output.className = 'sw-notification';
        output.setAttribute('role', 'status');
        document.body.append(output);
        output.textContent = text;
        const handle = Sw.task(() => { clearTimeout(timer); output.remove(); }, output);
        const timer = setTimeout(() => Sw.cancel(handle), duration || 3000);
    }),

    $SwTabs__deps: ['$Sw'],
    $SwTabs: {
        select(root, panelId, key, current) {
            const tabs = [...root.querySelectorAll('[role=tab]')].filter(t => t.closest('[role=tablist]') === root);
            const panels = tabs.map(t => document.getElementById(t.getAttribute('aria-controls')));
            if (!tabs.length || panels.some(p => !p)) Sw.fail(Sw.MISSING);
            if (new Set(panels).size !== tabs.length) Sw.fail(Sw.INVALID);
            const enabled = tabs.filter(t => !t.disabled && t.getAttribute('aria-disabled') !== 'true' && !t.hidden);
            if (!enabled.length) Sw.fail(Sw.DENIED);
            let next = enabled.find(t => t.getAttribute('aria-selected') === 'true') || enabled[0];
            if (panelId != null) {
                next = tabs[panels.findIndex(p => p.id === panelId)];
                if (!next) Sw.fail(Sw.MISSING);
                if (!enabled.includes(next)) Sw.fail(Sw.DENIED);
            }
            if (key) {
                const vertical = root.getAttribute('aria-orientation') === 'vertical';
                const rtl = getComputedStyle(root).direction === 'rtl';
                const forward = vertical ? 'ArrowDown' : rtl ? 'ArrowLeft' : 'ArrowRight';
                const back = vertical ? 'ArrowUp' : rtl ? 'ArrowRight' : 'ArrowLeft';
                const index = enabled.indexOf(current);
                if (key === 'Home') next = enabled[0];
                else if (key === 'End') next = enabled[enabled.length - 1];
                else if (key === forward || key === back) {
                    next = enabled[(index + (key === forward ? 1 : -1) + enabled.length) % enabled.length];
                } else if (key === 'Enter' || key === ' ') next = current;
                else return 0;
            }
            tabs.forEach((tab, i) => {
                const active = tab === next;
                tab.setAttribute('aria-selected', String(active));
                tab.tabIndex = active ? 0 : -1;
                panels[i].hidden = !active;
                panels[i].setAttribute('role', 'tabpanel');
                if (tab.id) panels[i].setAttribute('aria-labelledby', tab.id);
            });
            if (key) next.focus();
            return 1;
        },
        mount(root, panel) {
            const widget = Sw.widgets.get(root);
            if (widget && widget.kind !== 'tabs') Sw.fail(Sw.BUSY);
            root.setAttribute('role', 'tablist');
            this.select(root, panel);
            if (widget) return;
            const controller = new AbortController();
            const handle = event => {
                const tab = event.target.closest('[role=tab]');
                if (!tab || tab.closest('[role=tablist]') !== root || event.altKey || event.ctrlKey || event.metaKey) return;
                const selected = Sw.run(() => this.select(root, tab.getAttribute('aria-controls'), event.key, tab));
                if (selected !== 0) event.preventDefault();
            };
            root.addEventListener('click', handle, {signal: controller.signal});
            root.addEventListener('keydown', handle, {signal: controller.signal});
            Sw.widgets.set(root, {kind: 'tabs', refresh: () => this.select(root), destroy: () => controller.abort()});
        }
    },
    sw_tabs_mount__deps: ['$SwTabs'],
    sw_tabs_mount: (id, panel) => Sw.run(() => SwTabs.mount(Sw.node(id), panel ? Sw.text(panel) : null)),
    $SwLocale__deps: ['$Sw', 'sw_t', 'sw_client_language_rtl'],
    $SwLocale: {
        attributes: ['placeholder', 'title', 'alt', 'aria-label'],
        element(root) {
            return root === document ? document.documentElement : root;
        },
        language(root) {
            return this.element(root).closest?.('[lang]')?.getAttribute('lang') || 'en';
        },
        catalog(node) {
            for (; node; node = node.parentNode) {
                const tr = Sw.scopes.get(node)?.translator;
                if (tr) return tr;
            }
            return 0;
        },
        set(root, code) {
            const element = this.element(root);
            if (!(element instanceof Element)) Sw.fail(Sw.INVALID);
            const locale = new Intl.Locale(code.replaceAll('_', '-'));
            const lang = locale.toString();
            const info = locale.getTextInfo?.() || locale.textInfo;
            let dir = info?.direction;
            if (!dir) {
                const ptr = Sw.string(lang);
                try { dir = _sw_client_language_rtl(ptr) ? 'rtl' : 'ltr'; }
                finally { _free(ptr); }
            }
            if (element.getAttribute('lang') !== lang) element.setAttribute('lang', lang);
            if (element.getAttribute('dir') !== dir) element.setAttribute('dir', dir);
        },
        translate(tr, lang, text) {
            if (!tr || !text) return text;
            const code = Sw.string(lang);
            let source = 0;
            try {
                source = Sw.string(text);
                const result = _sw_t(tr, code, source);
                return result === source ? text : Sw.text(result);
            } finally {
                _free(source);
                _free(code);
            }
        },
        update(node, element) {
            const previous = Sw.sources.get(node);
            const current = node.nodeValue;
            const source = previous?.rendered === current ? previous.source : current;
            const key = source.trim();
            if (!key && !previous) return;
            const mode = element.closest('[translate=""],[translate="yes" i],[translate="no" i]');
            const enabled = mode && !mode.matches('[translate="no" i]') && !element.isContentEditable;
            const tr = enabled ? this.catalog(element) : 0;
            if (!tr && !previous) return;
            const lang = this.language(element);
            if (previous?.rendered === current && previous.tr === tr && previous.lang === lang) return;
            const value = this.translate(tr, lang, key);
            const rendered = value === key ? source : source.replace(key, () => value);
            if (rendered === source) Sw.sources.delete(node);
            else Sw.sources.set(node, {source, rendered, tr, lang});
            if (rendered === current) return;
            if (node.nodeType === Node.TEXT_NODE && element instanceof HTMLOptionElement && !element.hasAttribute('value'))
                element.setAttribute('value', element.value);
            node.nodeValue = rendered;
        },
        render(root) {
            const walker = document.createTreeWalker(root, NodeFilter.SHOW_ELEMENT | NodeFilter.SHOW_TEXT);
            for (let node = root; node; node = walker.nextNode()) {
                if (node.nodeType === Node.TEXT_NODE) {
                    const parent = node.parentElement;
                    if (parent && !parent.matches('script,style,textarea,noscript')) this.update(node, parent);
                } else if (node instanceof Element) {
                    Sw.widgets.get(node)?.localize?.();
                    for (const name of this.attributes) {
                        const attr = node.getAttributeNode(name);
                        if (attr) this.update(attr, node);
                    }
                }
            }
        }
    },
    $SwPicker__deps: ['$Sw', '$SwLocale'],
    $SwPicker: {
        active: null,
        pad(value) { return String(value).padStart(2, '0'); },
        parseDate(value) {
            const match = /^(\d{4})-(\d{2})-(\d{2})$/.exec(value || '');
            if (!match) return null;
            const year = +match[1], month = +match[2], day = +match[3];
            if (month < 1 || month > 12 || day < 1) return null;
            const leap = (year % 4 === 0 && year % 100 !== 0) || year % 400 === 0;
            const days = [31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
            return day <= days[month - 1] ? { year, month, day } : null;
        },
        parseTime(value) {
            const match = /^([01]\d|2[0-3]):([0-5]\d)$/.exec(value || '');
            return match ? { hour: +match[1], minute: +match[2] } : null;
        },
        dateText(value) { return `${String(value.year).padStart(4, '0')}-${this.pad(value.month)}-${this.pad(value.day)}`; },
        timeText(hour, minute) { return `${this.pad(hour)}:${this.pad(minute)}`; },
        element(tag, className, text) {
            const node = document.createElement(tag);
            if (className) node.className = className;
            if (text != null) node.textContent = text;
            return node;
        },
        button(className, text, label) {
            const node = this.element('button', className, text);
            node.type = 'button';
            if (label) node.setAttribute('aria-label', label);
            return node;
        },
        label(node, text) {
            return SwLocale.translate(SwLocale.catalog(node), SwLocale.language(node), text) || text;
        },
        locale(lang) {
            try { return new Intl.Locale(lang || 'en'); }
            catch { return new Intl.Locale('en'); }
        },
        mount(input) {
            if (!(input instanceof HTMLInputElement) || !['date', 'time'].includes(input.dataset.picker)) Sw.fail(Sw.INVALID);
            if (Sw.widgets.has(input)) return;
            const kind = input.dataset.picker;
            const controller = new AbortController();
            const state = { kind, input, pop: null, doc: null, year: 0, month: 1, hour: 0, minute: 0 };
            input.readOnly = true;
            input.spellcheck = false;
            input.setAttribute('autocomplete', 'off');
            input.setAttribute('aria-haspopup', 'dialog');
            input.setAttribute('aria-expanded', 'false');
            if (!input.hasAttribute('placeholder')) input.setAttribute('placeholder', kind === 'date' ? 'YYYY-MM-DD' : 'HH:MM');
            const label = text => SwPicker.label(input, text);
            const commit = (value, close) => {
                if (input.value !== value) {
                    input.value = value;
                    input.dispatchEvent(new Event('input', { bubbles: true }));
                    input.dispatchEvent(new Event('change', { bubbles: true }));
                }
                if (close) closePicker();
            };
            const closePicker = () => {
                if (!state.pop) return;
                if (state.doc) { state.doc.abort(); state.doc = null; }
                if (state.pop.matches(':popover-open')) state.pop.hidePopover();
                state.pop.hidden = true;
                input.setAttribute('aria-expanded', 'false');
                if (SwPicker.active === widget) SwPicker.active = null;
            };
            const position = () => {
                const pop = state.pop;
                if (!pop || pop.hidden) return;
                const rect = input.getBoundingClientRect();
                const width = pop.offsetWidth, height = pop.offsetHeight, gap = 6, margin = 8;
                const rtl = getComputedStyle(input).direction === 'rtl';
                let left = rtl ? rect.right - width : rect.left;
                left = Math.max(margin, Math.min(left, innerWidth - width - margin));
                let top = rect.bottom + gap;
                if (top + height > innerHeight - margin && rect.top - height - gap >= margin) top = rect.top - height - gap;
                top = Math.max(margin, Math.min(top, innerHeight - height - margin));
                pop.style.left = `${Math.round(left)}px`;
                pop.style.top = `${Math.round(top)}px`;
            };
            const navKeys = ['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End'];
            const moveDay = (day, key) => {
                if (!day || !navKeys.includes(key)) return null;
                const current = +day.dataset.index;
                const rtl = getComputedStyle(state.pop).direction === 'rtl';
                let next = current;
                if (key === 'ArrowLeft') next += rtl ? 1 : -1;
                else if (key === 'ArrowRight') next += rtl ? -1 : 1;
                else if (key === 'ArrowUp') next -= 7;
                else if (key === 'ArrowDown') next += 7;
                else if (key === 'Home') next -= current % 7;
                else next += 6 - current % 7;
                next = Math.max(0, Math.min(41, next));
                return state.pop.querySelector(`.sw-picker-day[data-index="${next}"]`);
            };
            const moveOption = (option, key) => {
                if (!option || !navKeys.includes(key)) return null;
                const column = option.parentElement;
                if (key === 'ArrowLeft' || key === 'ArrowRight') {
                    const columns = [...state.pop.querySelectorAll('.sw-picker-column')];
                    const other = columns[columns.findIndex(node => node === column) === 0 ? 1 : 0];
                    const options = [...other.querySelectorAll('.sw-picker-option')];
                    return options[Math.min(+option.dataset.value, options.length - 1)] || null;
                }
                const options = [...column.querySelectorAll('.sw-picker-option')];
                let index = options.indexOf(option);
                if (key === 'Home') index = 0;
                else if (key === 'End') index = options.length - 1;
                else index = Math.max(0, Math.min(options.length - 1, index + (key === 'ArrowDown' ? 1 : -1)));
                return options[index];
            };
            const focusOption = option => {
                if (!option) return;
                const column = option.parentElement;
                for (const node of column.querySelectorAll('.sw-picker-option')) node.tabIndex = node === option ? 0 : -1;
                option.focus();
            };
            const focusInitial = () => {
                if (!state.pop || state.pop.hidden) return null;
                if (state.kind === 'date')
                    return state.pop.querySelector('.sw-picker-selected') || state.pop.querySelector('.sw-picker-today') || state.pop.querySelector('.sw-picker-day');
                return state.pop.querySelector('.sw-picker-column .sw-picker-selected') || state.pop.querySelector('.sw-picker-option');
            };
            const build = () => {
                const pop = SwPicker.element('div', `sw-picker sw-picker-${kind}`);
                pop.setAttribute('popover', 'manual');
                pop.setAttribute('role', 'dialog');
                pop.setAttribute('aria-label', label(kind === 'date' ? 'Choose date' : 'Choose time'));
                pop.hidden = true;
                pop.addEventListener('keydown', e => {
                    if (e.key === 'Escape') { e.preventDefault(); closePicker(); input.focus(); return; }
                    const option = e.target.closest?.('.sw-picker-option');
                    if (option) {
                        if (!navKeys.includes(e.key)) return;
                        const next = moveOption(option, e.key);
                        if (next && next !== option) focusOption(next);
                        e.preventDefault();
                        return;
                    }
                    const day = e.target.closest?.('.sw-picker-day');
                    if (!day || !navKeys.includes(e.key)) return;
                    const next = moveDay(day, e.key);
                    if (next) next.focus();
                    e.preventDefault();
                });
                (input.closest('dialog') || document.body).append(pop);
                return pop;
            };
            const renderDate = () => {
                const pop = state.pop;
                pop.replaceChildren();
                const lang = SwLocale.language(input);
                const locale = SwPicker.locale(lang);
                const today = new Date();
                const selected = SwPicker.parseDate(input.value);
                const header = SwPicker.element('div', 'sw-picker-header');
                const prev = SwPicker.button('sw-picker-nav', '‹', label('Previous month'));
                const next = SwPicker.button('sw-picker-nav', '›', label('Next month'));
                const title = SwPicker.element('div', 'sw-picker-title',
                    new Intl.DateTimeFormat(lang, { month: 'long', year: 'numeric' }).format(new Date(state.year, state.month - 1, 1)));
                prev.addEventListener('click', () => {
                    if (--state.month < 1) { state.month = 12; state.year--; }
                    renderDate();
                });
                next.addEventListener('click', () => {
                    if (++state.month > 12) { state.month = 1; state.year++; }
                    renderDate();
                });
                header.append(prev, title, next);
                const weekInfo = locale.getWeekInfo?.() || locale.weekInfo;
                const firstJs = (weekInfo?.firstDay || 1) % 7;
                const weekdays = SwPicker.element('div', 'sw-picker-weekdays');
                const weekdayFormat = new Intl.DateTimeFormat(lang, { weekday: 'short' });
                for (let i = 0; i < 7; ++i) {
                    const cell = SwPicker.element('span', 'sw-picker-weekday',
                        weekdayFormat.format(new Date(2024, 0, 7 + ((firstJs + i) % 7))));
                    cell.setAttribute('aria-hidden', 'true');
                    weekdays.append(cell);
                }
                const grid = SwPicker.element('div', 'sw-picker-grid');
                grid.setAttribute('role', 'grid');
                const first = new Date(state.year, state.month - 1, 1);
                const offset = (first.getDay() - firstJs + 7) % 7;
                const fullFormat = new Intl.DateTimeFormat(lang, { weekday: 'long', year: 'numeric', month: 'long', day: 'numeric' });
                const selectedText = selected ? SwPicker.dateText(selected) : '';
                for (let i = 0; i < 42; ++i) {
                    const date = new Date(state.year, state.month - 1, 1 - offset + i);
                    const value = SwPicker.dateText({ year: date.getFullYear(), month: date.getMonth() + 1, day: date.getDate() });
                    const day = SwPicker.button('sw-picker-day', String(date.getDate()), fullFormat.format(date));
                    day.dataset.index = String(i);
                    day.dataset.date = value;
                    if (date.getMonth() !== state.month - 1) day.classList.add('sw-picker-outside');
                    if (value === selectedText) { day.classList.add('sw-picker-selected'); day.setAttribute('aria-pressed', 'true'); }
                    if (date.getFullYear() === today.getFullYear() && date.getMonth() === today.getMonth() && date.getDate() === today.getDate()) {
                        day.classList.add('sw-picker-today');
                        day.setAttribute('aria-current', 'date');
                    }
                    day.addEventListener('click', () => commit(value, true));
                    grid.append(day);
                }
                const footer = SwPicker.element('div', 'sw-picker-footer');
                const clear = SwPicker.button('sw-picker-action', label('Clear'));
                const current = SwPicker.button('sw-picker-action', label('Today'));
                clear.addEventListener('click', () => commit('', true));
                current.addEventListener('click', () => {
                    const now = new Date();
                    commit(SwPicker.dateText({ year: now.getFullYear(), month: now.getMonth() + 1, day: now.getDate() }), true);
                });
                footer.append(clear, current);
                pop.append(header, weekdays, grid, footer);
            };
            const renderTime = () => {
                const pop = state.pop;
                pop.replaceChildren();
                const selected = SwPicker.parseTime(input.value);
                state.hour = selected ? selected.hour : 0;
                state.minute = selected ? selected.minute : 0;
                const header = SwPicker.element('div', 'sw-picker-header');
                header.append(SwPicker.element('div', 'sw-picker-title', label('Time')));
                const headings = SwPicker.element('div', 'sw-picker-time-head');
                headings.append(SwPicker.element('span', '', label('Hour')), SwPicker.element('span', '', label('Minute')));
                const columns = SwPicker.element('div', 'sw-picker-columns');
                const updateColumn = (column, value) => {
                    for (const node of column.querySelectorAll('.sw-picker-option')) {
                        const active = +node.dataset.value === value;
                        node.classList.toggle('sw-picker-selected', active);
                        node.setAttribute('aria-selected', String(active));
                        node.tabIndex = active ? 0 : -1;
                    }
                };
                const column = (kind, count, value, pick) => {
                    const root = SwPicker.element('div', `sw-picker-column sw-picker-${kind}`);
                    root.setAttribute('role', 'listbox');
                    root.setAttribute('aria-label', label(kind === 'hour' ? 'Hour' : 'Minute'));
                    for (let i = 0; i < count; ++i) {
                        const option = SwPicker.button('sw-picker-option', SwPicker.pad(i));
                        option.setAttribute('role', 'option');
                        option.dataset.value = String(i);
                        option.tabIndex = i === value ? 0 : -1;
                        option.setAttribute('aria-selected', String(i === value));
                        if (i === value) option.classList.add('sw-picker-selected');
                        option.addEventListener('click', () => pick(i, root));
                        root.append(option);
                    }
                    return root;
                };
                const hours = column('hour', 24, state.hour, (value, root) => {
                    state.hour = value;
                    commit(SwPicker.timeText(state.hour, state.minute), false);
                    updateColumn(root, value);
                });
                const minutes = column('minute', 60, state.minute, value => {
                    state.minute = value;
                    commit(SwPicker.timeText(state.hour, state.minute), true);
                });
                columns.append(hours, minutes);
                pop.append(header, headings, columns);
                requestAnimationFrame(() => {
                    if (!state.pop || state.pop.hidden) return;
                    for (const root of columns.children) {
                        const option = root.querySelector('.sw-picker-selected');
                        if (option) root.scrollTop = option.offsetTop - root.clientHeight / 2 + option.offsetHeight / 2;
                    }
                });
            };
            const render = () => (state.kind === 'date' ? renderDate() : renderTime());
            const open = () => {
                if (input.disabled) return;
                if (SwPicker.active === widget && state.pop && !state.pop.hidden) { position(); return; }
                if (SwPicker.active && SwPicker.active !== widget) SwPicker.active.close();
                const host = input.closest('dialog') || document.body;
                if (!state.pop) state.pop = build();
                if (state.pop.parentNode !== host) host.append(state.pop);
                if (!state.doc) {
                    state.doc = new AbortController();
                    const signal = state.doc.signal;
                    document.addEventListener('pointerdown', e => {
                        if (e.target === input || state.pop.contains(e.target)) return;
                        closePicker();
                    }, { signal, capture: true });
                    document.addEventListener('keydown', e => {
                        if (e.key === 'Escape' && !state.pop.hidden) { e.preventDefault(); closePicker(); input.focus(); }
                        else if (e.key === 'Tab' && !state.pop.hidden) closePicker();
                    }, { signal, capture: true });
                    window.addEventListener('resize', position, { signal, passive: true });
                    window.addEventListener('scroll', position, { signal, capture: true, passive: true });
                }
                if (state.kind === 'date') {
                    const selected = SwPicker.parseDate(input.value);
                    const base = selected ? new Date(selected.year, selected.month - 1, selected.day) : new Date();
                    state.year = base.getFullYear();
                    state.month = base.getMonth() + 1;
                }
                state.pop.hidden = false;
                render();
                if (state.pop.showPopover && !state.pop.matches(':popover-open')) {
                    try { state.pop.showPopover(); } catch {}
                }
                position();
                input.setAttribute('aria-expanded', 'true');
                SwPicker.active = widget;
            };
            const widget = {
                kind: 'picker',
                open,
                close: closePicker,
                refresh() { if (state.pop && !state.pop.hidden) { render(); position(); } },
                destroy() {
                    closePicker();
                    controller.abort();
                    state.pop?.remove();
                }
            };
            input.addEventListener('click', () => { if (!input.disabled) open(); }, { signal: controller.signal });
            input.addEventListener('keydown', e => {
                if (input.disabled) return;
                if (e.key === 'ArrowDown' || (e.altKey && e.key === 'ArrowDown')) {
                    e.preventDefault();
                    const wasOpen = state.pop && !state.pop.hidden;
                    open();
                    const current = focusInitial();
                    if (!current) return;
                    if (!wasOpen) {
                        if (state.kind === 'date') current.focus();
                        else focusOption(current);
                        return;
                    }
                    const next = state.kind === 'date' ? moveDay(current, e.key) : moveOption(current, e.key);
                    if (state.kind === 'date') (next || current).focus();
                    else focusOption(next || current);
                    return;
                }
                if (state.pop && !state.pop.hidden && navKeys.includes(e.key)) {
                    const current = focusInitial();
                    if (!current) return;
                    e.preventDefault();
                    if (state.kind === 'date') {
                        const next = moveDay(current, e.key);
                        (next || current).focus();
                    } else {
                        focusOption(moveOption(current, e.key) || current);
                    }
                }
            }, { signal: controller.signal });
            const dialog = input.closest('dialog');
            if (dialog) dialog.addEventListener('close', () => closePicker(), { signal: controller.signal });
            Sw.widgets.set(input, widget);
        }
    },
    sw_set_language__deps: ['$SwLocale'],
    sw_set_language: (id, lang) => Sw.check(() => {
        const root = Sw.node(id, Node);
        SwLocale.set(root, Sw.required(lang));
        SwLocale.render(root);
    }),
    sw_read_language__deps: ['$SwLocale'],
    sw_read_language: id => Sw.run(() => Sw.string(SwLocale.language(Sw.node(id, Node)))),
    $SwUI__deps: ['$Sw', '$SwIO', '$SwTabs', '$SwLocale', '$SwPicker', 'sw_client_translator_retain', 'sw_translator_destroy'],
    $SwUI: {
        scope(node) {
            for (; node; node = node.parentNode) {
                const scope = Sw.scopes.get(node);
                if (scope) return scope;
            }
        },
        enabled(node) {
            return !node.disabled && node.getAttribute('aria-disabled') !== 'true' && !node.closest('[hidden]');
        },
        controls(node) {
            const id = node.getAttribute('aria-controls');
            return id && node.ownerDocument.getElementById(id);
        },
        items(root, tree) {
            const css = tree ? '[role=treeitem]' : '[role=menuitem],[role=menuitemcheckbox],[role=menuitemradio]';
            return [...root.querySelectorAll(css)].filter(item => this.enabled(item) &&
                (!item.parentElement.closest('[role=tree],[role=menu]') || item.parentElement.closest('[role=tree],[role=menu]') === root));
        },
        rove(items, selected) {
            for (const item of items) item.tabIndex = item === selected ? 0 : -1;
        },
        move(items, current, key, wrap) {
            if (key === 'Home') return items[0];
            if (key === 'End') return items.at(-1);
            const step = key === 'ArrowDown' ? 1 : key === 'ArrowUp' ? -1 : 0;
            if (!step || !items.length) return null;
            if (!current) return step > 0 ? items[0] : items.at(-1);
            const index = items.indexOf(current) + step;
            return wrap ? items[(index + items.length) % items.length] : items[index] || current;
        },
        navigate(root, e, tree) {
            const items = this.items(root, tree);
            const current = items.findLast(item => item.contains(e.target));
            if (!current) return;
            const key = e.key;
            const group = current.querySelector(':scope > [role=group]') || this.controls(current);
            let next = this.move(items, current, key, !tree);
            if (tree && (key === 'ArrowRight' || key === 'ArrowLeft')) {
                const expand = key === 'ArrowRight';
                if (group && expand === group.hidden) {
                    group.hidden = !expand;
                    current.setAttribute('aria-expanded', String(expand));
                    next = current;
                } else next = expand ? items.find(i => i !== current && current.contains(i)) :
                    current.parentElement.closest('[role=treeitem]');
            } else if (key === 'Escape' && !tree) {
                if (root.matches(':popover-open')) root.hidePopover();
                else root.hidden = true;
                const invoker = [...document.querySelectorAll('[aria-controls]')].find(n => this.controls(n) === root);
                if (invoker) { invoker.setAttribute('aria-expanded', 'false'); invoker.focus(); }
            } else if (key === 'Enter' || key === ' ') current.click();
            else if (e.type === 'click') {
                this.rove(items, current);
                if (tree) {
                    items.forEach(i => i.setAttribute('aria-selected', String(i === current)));
                    if (group) {
                        group.hidden = !group.hidden;
                        current.setAttribute('aria-expanded', String(!group.hidden));
                    }
                } else if (current.matches('[role=menuitemcheckbox],[role=menuitemradio]')) {
                    const radio = current.matches('[role=menuitemradio]');
                    if (radio) items.filter(i => i.matches('[role=menuitemradio]')).forEach(i => i.setAttribute('aria-checked', 'false'));
                    current.setAttribute('aria-checked', String(radio || current.getAttribute('aria-checked') !== 'true'));
                }
                return;
            } else if (!next) return;
            if (next) { this.rove(items, next); next.focus(); }
            e.preventDefault();
        },
        combo(box, e) {
            const list = this.controls(box);
            if (!list || box.disabled) return;
            const items = [...list.querySelectorAll('[role=option]')].filter(o => !o.hidden && !o.disabled && o.getAttribute('aria-disabled') !== 'true');
            const current = items.find(o => o.id && o.id === box.getAttribute('aria-activedescendant'));
            const key = e.key;
            const clicked = e.target.closest('[role=option]');
            let selected = clicked || (key === 'Enter' && !list.hidden ? current : null);
            const next = this.move(items, current, key, false);
            if (selected && !items.includes(selected)) return;
            const close = selected || key === 'Escape' || key === 'Tab' || e.type === 'focusout';
            if (!close && !next && !['click','input'].includes(e.type)) return;
            list.hidden = !!close;
            box.setAttribute('aria-expanded', String(!close));
            if (selected) {
                const value = selected.getAttribute('value') ?? selected.textContent.trim();
                if ('value' in box) box.value = value;
                else box.textContent = value;
                for (const item of items) item.setAttribute('aria-selected', String(item === selected));
                box.focus();
                box.dispatchEvent(new Event('change', {bubbles: true}));
            }
            if (next) {
                if (!next.id) next.id = 'sw-option-' + Sw.alloc();
                box.setAttribute('aria-activedescendant', next.id);
                next.scrollIntoView({block: 'nearest'});
            } else box.removeAttribute('aria-activedescendant');
            if ((key && key !== 'Tab') || selected) e.preventDefault();
        },
        sort(table, heading) {
            const desc = heading.getAttribute('aria-sort') === 'ascending';
            const widget = Sw.widgets.get(table);
            if (widget?.sort) return widget.sort(heading.id, desc);
            const collator = new Intl.Collator(SwLocale.language(table), {numeric: true});
            const text = row => row.cells[heading.cellIndex]?.textContent.trim() || '';
            for (const body of table.tBodies) {
                const rows = [...body.rows].sort((a,b) => (desc ? -1 : 1) * collator.compare(text(a), text(b)));
                for (const row of rows) body.append(row);
            }
            for (const th of table.tHead.querySelectorAll('th')) th.removeAttribute('aria-sort');
            heading.setAttribute('aria-sort', desc ? 'descending' : 'ascending');
        },
        mount(root, selectors, delay, fn, ctx, translator, lang) {
            if (Sw.scopes.has(root)) return Sw.scopes.get(root).id;
            const [forms, tabs, menus, boxes, trees, tables] = selectors;
            const pickers = 'input[data-picker]';
            for (const css of selectors) if (css) document.documentElement.matches(css);
            const controller = new AbortController();
            const jobs = new Map();
            const autoTabs = new Set();
            const scope = {translator};
            const active = node => this.scope(node) === scope;
            const match = (node, css) => css && node.matches(css);
            const find = (node, css) => {
                const target = css && node.closest(css);
                return target && active(target) ? target : null;
            };
            const each = (css, visit) => {
                if (!css) return;
                if (root.matches?.(css)) visit(root);
                for (const el of root.querySelectorAll(css)) if (active(el)) visit(el);
            };
            const scan = () => {
                for (const [form, job] of jobs) if (!active(form)) Sw.cancel(job);
                for (const node of autoTabs) {
                    if (active(node) && match(node, tabs)) continue;
                    if (Sw.widgets.get(node)?.scope === scope) Sw.drop(node);
                    autoTabs.delete(node);
                }
                each(tabs, node => Sw.run(() => {
                    const existing = Sw.widgets.get(node);
                    if (!existing) {
                        SwTabs.mount(node);
                        Sw.widgets.get(node).scope = scope;
                        autoTabs.add(node);
                    } else if (existing.scope === scope) existing.refresh();
                }));
                each(trees, tree => {
                    for (const item of tree.querySelectorAll('[role=treeitem][aria-expanded]')) {
                        const group = item.querySelector(':scope > [role=group]');
                        if (group) group.hidden = item.getAttribute('aria-expanded') === 'false';
                    }
                });
                for (const css of [trees, menus]) each(css, node => {
                    const items = this.items(node, css === trees);
                    this.rove(items, items.find(i => i.tabIndex === 0) || items[0]);
                });
                each(boxes, box => {
                    const list = this.controls(box);
                    if (!list) return;
                    if (!box.hasAttribute('aria-expanded')) box.setAttribute('aria-expanded', 'false');
                    list.hidden = box.getAttribute('aria-expanded') !== 'true';
                });
                each(pickers, node => {
                    if (!Sw.widgets.has(node)) SwPicker.mount(node);
                });
                each(tables, table => {
                    for (const th of table.tHead?.querySelectorAll('th[id]') || []) {
                        if (!th.querySelector('button')) th.tabIndex = 0;
                    }
                });
            };
            scope.scan = scan;
            const parentScope = this.scope(root.parentNode);
            const observer = new MutationObserver(records => {
                const translate = SwLocale.catalog(root);
                let structural = false;
                for (const record of records) {
                    if (record.type === 'childList') structural = true;
                    if (!translate && record.attributeName !== 'lang') continue;
                    if (!active(record.target)) continue;
                    if (record.type === 'childList') {
                        for (const node of record.addedNodes)
                            if (active(node)) SwLocale.render(node);
                    } else if (record.type === 'attributes' && SwLocale.attributes.includes(record.attributeName)) {
                        const attr = record.target.getAttributeNode(record.attributeName);
                        if (attr) SwLocale.update(attr, record.target);
                    } else SwLocale.render(record.target);
                }
                if (structural) scan();
            });
            const element = SwLocale.element(root);
            const initial = ['lang', 'dir'].map(name => element.getAttribute?.(name));
            if (lang || (translator && root === document)) SwLocale.set(root, lang || SwLocale.language(root));
            if (translator) _sw_client_translator_retain(translator);
            scope.id = Sw.task(() => {
                Sw.scopes.delete(root);
                controller.abort();
                observer.disconnect();
                for (const job of jobs.values()) Sw.cancel(job);
                for (const node of autoTabs) if (Sw.widgets.get(node)?.scope === scope) Sw.drop(node);
                if (translator) _sw_translator_destroy(translator);
                if (element instanceof Element) {
                    ['lang', 'dir'].forEach((name, i) => {
                        if (initial[i] == null) element.removeAttribute(name);
                        else element.setAttribute(name, initial[i]);
                    });
                }
                if (translator || lang || SwLocale.catalog(root)) SwLocale.render(root);
                const parent = this.scope(root.parentNode);
                if (parent) queueMicrotask(() => {
                    if (Sw.handles.has(parent.id)) parent.scan();
                });
            }, root);
            Sw.scopes.set(root, scope);
            parentScope?.scan();
            const on = (type, handler) => root.addEventListener(type, e => {
                if (e.defaultPrevented || !(e.target instanceof Element) || !active(e.target)) return;
                Sw.run(() => handler(e));
            }, {signal: controller.signal});
            const send = (form, button) => {
                const target = this.controls(form);
                if (!target || !active(form)) return false;
                Sw.cancel(jobs.get(form));
                const id = SwIO.send(form, button, target, {owner: form, fn, ctx, finish: key => {
                    if (jobs.get(form) === key) jobs.delete(form);
                }});
                jobs.set(form, id);
                return true;
            };
            on('submit', e => {
                const form = e.target;
                if (!(form instanceof HTMLFormElement) || !match(form, forms)) return;
                if (Sw.formProperty(form, 'method') === 'dialog' || e.submitter?.formMethod === 'dialog') return;
                if (send(form, e.submitter || undefined)) e.preventDefault();
            });
            on('input', e => {
                if (match(e.target, boxes) && !e.isComposing) this.combo(e.target, e);
                const form = e.target.form;
                if (!form || !match(form, forms) || !form.matches('[role=search]') || !active(form)) return;
                Sw.cancel(jobs.get(form));
                if (e.isComposing) return;
                const job = Sw.delay(form, scope, delay || 250, () => {
                    if (Sw.handles.has(scope.id) && active(form) && HTMLFormElement.prototype.checkValidity.call(form))
                        Sw.run(() => send(form));
                }, () => jobs.delete(form));
                jobs.set(form, job);
            });
            const ownerBox = node => {
                const option = node.closest('[role=option]');
                if (!option || !boxes) return;
                return [...root.querySelectorAll(boxes)].find(box => active(box) && this.controls(box)?.contains(option));
            };
            on('pointerdown', e => { if (ownerBox(e.target)) e.preventDefault(); });
            on('focusout', e => {
                if (match(e.target, boxes) && !this.controls(e.target)?.contains(e.relatedTarget)) this.combo(e.target, e);
            });
            const interact = e => {
                if (e.altKey || e.ctrlKey || e.metaKey || e.isComposing) return;
                const node = e.target;
                const box = find(node, boxes) || ownerBox(node);
                if (box) return this.combo(box, e);
                const menu = find(node, menus);
                if (menu) return this.navigate(menu, e, false);
                const tree = find(node, trees);
                if (tree) return this.navigate(tree, e, true);
                const table = find(node, tables);
                const th = table && node.closest('th[id]');
                if (th && table.tHead?.contains(th) && (e.type === 'click' || node === th && ['Enter',' '].includes(e.key))) {
                    this.sort(table, th);
                    e.preventDefault();
                }
            };
            on('click', interact);
            on('keydown', interact);
            observer.observe(root, {
                childList: true, subtree: true, characterData: true,
                attributeFilter: ['lang', 'translate', ...SwLocale.attributes]
            });
            if (lang || SwLocale.catalog(root)) SwLocale.render(root);
            scan();
            return scope.id;
        }
    },
    sw_ui_mount__deps: ['$SwUI'],
    sw_ui_mount: (id, forms, tabs, menus, boxes, trees, tables, delay, fn, ctx, translator, lang) => Sw.run(() => {
        const defaults = ['form[aria-controls]', '[role=tablist]', '[role=menu]', '[role=combobox]', '[role=tree]', 'table.sortable'];
        const selectors = [forms,tabs,menus,boxes,trees,tables].map((ptr,i) => ptr ? Sw.text(ptr) : defaults[i]);
        return SwUI.mount(Sw.node(id, Node), selectors, delay, fn, ctx, translator, lang ? Sw.required(lang) : null);
    }),
    sw_timer_start__deps: ['sw_client_tick'],
    sw_timer_start: (kind, ms, fn, ctx) => Sw.run(() => {
        const fire = time => {
            if (!Sw.handles.has(id)) return;
            if (kind !== 1) Sw.handles.delete(id);
            _sw_client_tick(fn, time ?? performance.now(), ctx);
        };
        const timer = kind === 2 ? requestAnimationFrame(fire) : kind ? setInterval(fire, ms) : setTimeout(fire, ms);
        const id = Sw.task(() => kind === 2 ? cancelAnimationFrame(timer) : clearTimeout(timer));
        return id;
    }),
    sw_timer_debounce__deps: ['sw_client_tick'],
    sw_timer_debounce: (owner, key, ms, fn, ctx) => Sw.run(() =>
        Sw.delay(Sw.node(owner, Node), Sw.required(key), ms, () => _sw_client_tick(fn, performance.now(), ctx))),
    sw_update_history: (url, replace) => Sw.run(() => {
        const target = Sw.url(Sw.required(url), true);
        if (replace) history.replaceState(history.state, '', target);
        else history.pushState(null, '', target);
    }),
    sw_build_url: (url, name, value) => Sw.run(() => Sw.string(Sw.query(Sw.url(Sw.required(url)), name, value))),
    sw_navigate: (url, replace) => Sw.check(() => {
        const target = Sw.url(Sw.required(url));
        if (replace) location.replace(target);
        else location.assign(target);
    }),
    sw_read_query: name => Sw.run(() => Sw.string(new URL(location.href).searchParams.get(Sw.required(name)))),
    sw_set_query: (link, name, value) => Sw.check(() => {
        const node = Sw.node(link, HTMLAnchorElement);
        node.href = Sw.query(Sw.url(node.href), name, value);
    }),
    sw_storage_access: (store, key, value, write) => Sw.run(() => {
        if (store !== 0 && store !== 1) Sw.fail(Sw.INVALID);
        const storage = store ? sessionStorage : localStorage;
        const name = Sw.text(key);
        if (!write) return Sw.string(storage.getItem(name));
        if (value) storage.setItem(name, Sw.text(value));
        else storage.removeItem(name);
    }),

    $SwIO__deps: ['$Sw', 'sw_client_result', 'sw_client_component', 'sw_client_chunk', 'sw_client_progress', 'malloc', 'free'],
    $SwIO: {
        emit(id, fn, ctx, type, result, final = true) {
            if (!Sw.handles.has(id)) return;
            if (final) Sw.handles.delete(id);
            if (!fn) return;
            const strings = [];
            const string = value => {
                if (value == null) return 0;
                const pointer = Sw.string(value);
                strings.push(pointer);
                return pointer;
            };
            let data = 0;
            const bytes = result.bytes;
            try {
                if (bytes) {
                    data = _malloc(bytes.length + 1);
                    if (data) {
                        HEAPU8.set(bytes, data);
                        HEAPU8[data + bytes.length] = 0;
                    } else result.error = Sw.LIMIT;
                }
                if (result.headers) Sw.headers.set(id, result.headers);
                _sw_client_result(fn, ctx, string(type), id, result.error || 0, result.status || 0,
                    string(result.message), string(result.name), string(result.mime), data, data ? bytes.length : 0);
            } finally {
                Sw.headers.delete(id);
                for (const ptr of strings) _free(ptr);
                _free(data);
            }
        },
        async read(response, limit, id, hooks, buffer) {
            if (!response.body) return new Uint8Array();
            const reader = response.body.getReader();
            const total = Number(response.headers.get('content-length'));
            const chunks = [];
            let size = 0;
            try {
                while (Sw.handles.has(id)) {
                    const {value, done} = await reader.read();
                    if (done || !Sw.handles.has(id)) break;
                    size += value.length;
                    if (size > limit) Sw.fail(Sw.LIMIT);
                    if (hooks.chunk) {
                        const data = _malloc(value.length);
                        if (!data) Sw.fail(Sw.LIMIT);
                        try {
                            HEAPU8.set(value, data);
                            if (!_sw_client_chunk(hooks.chunk, data, value.length, hooks.ctx)) Sw.fail(Sw.DENIED);
                        } finally { _free(data); }
                    }
                    if (hooks.progress && Sw.handles.has(id)) {
                        _sw_client_progress(hooks.progress, size, Number.isSafeInteger(total) && total > 0 ? total : 0, hooks.ctx);
                    }
                    if (buffer) chunks.push(value);
                }
            } catch (e) {
                reader.cancel().catch(() => {});
                throw e;
            }
            if (!buffer) return null;
            const bytes = new Uint8Array(size);
            let offset = 0;
            for (const chunk of chunks) {
                bytes.set(chunk, offset);
                offset += chunk.length;
            }
            return bytes;
        },
        request(url, options, limit, timeout, target, apply, done, hooks = {}) {
            const controller = new AbortController();
            if (target) Sw.cancel(Sw.loads.get(target));
            const finish = () => {
                clearTimeout(timer);
                if (target && Sw.loads.get(target) === id) {
                    Sw.loads.delete(target);
                    target.removeAttribute('aria-busy');
                }
                hooks.finish?.(id);
            };
            const id = Sw.task(() => { finish(); controller.abort(); }, hooks.owner || target);
            if (target) {
                Sw.handles.get(id).target = target;
                Sw.loads.set(target, id);
                target.setAttribute('aria-busy', 'true');
                target.classList.remove('sw-error');
            }
            const timer = setTimeout(() => controller.abort(), timeout || 30000);
            const result = {};
            fetch(url, {...options, signal: controller.signal}).then(async response => {
                result.status = response.status;
                result.headers = response.headers;
                result.mime = response.headers.get('content-type') || '';
                result.bytes = await this.read(response, limit || 8 * 1024 * 1024, id, hooks, !hooks.chunk || !!apply);
                if (!Sw.handles.has(id)) return;
                if (!response.ok) {
                    result.error = Sw.HTTP;
                    result.message = response.statusText;
                } else if (apply) {
                    if (response.status === 204 || options.method === 'HEAD') return;
                    if (result.mime.split(';')[0].trim().toLowerCase() !== 'text/html') Sw.fail(Sw.CONTENT);
                    const template = document.createElement('template');
                    template.innerHTML = new TextDecoder().decode(result.bytes);
                    const fragment = template.content;
                    try {
                        if (hooks.prepare && !_sw_client_component(hooks.prepare, Sw.id(fragment), hooks.ctx)) Sw.fail(Sw.CONTENT);
                        if (!Sw.handles.has(id)) return;
                        apply(fragment, id);
                        target.classList.toggle('sw-empty', !target.childElementCount && !target.textContent.trim());
                    } finally { Sw.release(fragment); }
                }
            }).catch(e => {
                result.error = controller.signal.aborted ? Sw.TIMEOUT : typeof e === 'number' ? e : Sw.NETWORK;
                result.message = e.message;
            }).then(() => {
                if (!Sw.handles.has(id)) return;
                if (result.error && target) target.classList.add('sw-error');
                finish();
                done(id, result);
            });
            return id;
        },
        send(element, button, root, hooks) {
            const formValue = (key, override) => button?.hasAttribute(override) ? button[override] : Sw.formProperty(element, key);
            if (!hooks.address && !element) Sw.fail(Sw.INVALID);
            const url = Sw.url(hooks.address || formValue('action', 'formAction'), !!root);
            const method = (hooks.method || (element ? formValue('method', 'formMethod') : hooks.data ? 'POST' : 'GET')).toUpperCase();
            const options = {method, headers: hooks.headers || new Headers()};
            if (root) options.mode = 'same-origin';
            if (element) {
                const fields = new FormData(element, button);
                const query = method === 'GET' || method === 'HEAD';
                const encoding = formValue('enctype', 'formEnctype');
                if (!query && encoding === 'multipart/form-data') options.body = fields;
                else {
                    if (!query && encoding !== 'application/x-www-form-urlencoded') Sw.fail(Sw.UNSUPPORTED);
                    const params = query ? url.searchParams : new URLSearchParams();
                    for (const [key, value] of fields) params.append(key, value instanceof File ? value.name : value);
                    if (!query) options.body = params;
                }
            } else if (hooks.data) {
                if (method === 'GET' || method === 'HEAD') Sw.fail(Sw.INVALID);
                options.body = hooks.data;
            }
            const apply = (content, id) => {
                if (hooks.swap === 1) root.append(content);
                else if (hooks.swap === 2) root.prepend(content);
                else if (hooks.swap === 3) {
                    const job = Sw.handles.get(id);
                    job.target = null;
                    if (job.owner === root) job.owner = null;
                    Sw.replaceNode(root, content);
                } else Sw.replace(root, content);
            };
            return this.request(url, options, hooks.limit, hooks.timeout, root, root ? apply : null,
                (id, result) => this.emit(id, hooks.fn, hooks.ctx, root ? 'html' : 'fetch', result), hooks);
        },
        operation(type, promise, fn, ctx, owner) {
            const id = Sw.task(() => {}, owner);
            promise.then(result => this.emit(id, fn, ctx, type, result),
                e => this.emit(id, fn, ctx, type, {error: Sw.error(e), message: e.message}));
            return id;
        }
    },
    sw_fetch_start__deps: ['$SwIO'],
    sw_fetch_start: (address, method, mime, data, size, form, submitter, timeout, limit, fn, ctx, owner,
                     target, swap, pairs, count, prepare, chunk, progress) => Sw.run(() => {
        if (limit < 0 || timeout < 0 || count < 0 || pairs + count * 8 > HEAPU8.length) Sw.fail(Sw.LIMIT);
        const headers = new Headers();
        if (mime && !form) headers.set('Content-Type', Sw.text(mime));
        for (let i = 0; i < count; ++i) {
            const index = (pairs >> 2) + 2 * i;
            headers.append(Sw.required(HEAPU32[index]), Sw.text(HEAPU32[index + 1]));
        }
        return SwIO.send(form ? Sw.node(form, HTMLFormElement) : null, submitter ? Sw.node(submitter) : undefined,
            target ? Sw.node(target) : null, {
                address: address && Sw.required(address), method: method && Sw.required(method),
                data: data && Sw.bytes(data, size), owner: owner && Sw.node(owner, Node),
                timeout, limit, fn, ctx, swap, headers, prepare, chunk, progress
            });
    }),
    sw_read_header: (id, name) => Sw.run(() => {
        const headers = Sw.headers.get(id);
        if (!headers) Sw.fail(Sw.STALE);
        return Sw.string(headers.get(Sw.required(name)));
    }),
    sw_clipboard_access__deps: ['$SwIO'],
    sw_clipboard_access: (text, fn, ctx) => Sw.run(() => {
        if (!navigator.clipboard) Sw.fail(Sw.UNSUPPORTED);
        const promise = text ? navigator.clipboard.writeText(Sw.text(text)).then(() => ({})) :
            navigator.clipboard.readText().then(value => ({bytes: new TextEncoder().encode(value), mime: 'text/plain'}));
        return SwIO.operation(text ? 'write' : 'read', promise, fn, ctx);
    }),
    sw_file_read__deps: ['$SwIO'],
    sw_file_read: (input, index, fn, ctx) => Sw.run(() => {
        const node = Sw.node(input, HTMLInputElement);
        if (!node.files) Sw.fail(Sw.INVALID);
        const file = node.files[index];
        if (!file) Sw.fail(Sw.MISSING);
        if (file.size >= 2147483647) Sw.fail(Sw.LIMIT);
        return SwIO.operation('file', file.arrayBuffer().then(buffer => ({
            bytes: new Uint8Array(buffer), name: file.name, mime: file.type
        })), fn, ctx, node);
    }),
    sw_file_download: (name, mime, data, size) => Sw.run(() => {
        const link = document.createElement('a');
        link.download = Sw.required(name);
        link.href = URL.createObjectURL(new Blob([Sw.bytes(data, size)], {type: mime ? Sw.text(mime) : ''}));
        link.click();
        setTimeout(() => URL.revokeObjectURL(link.href), 1000);
    }),
    sw_stream_open__deps: ['$SwIO'],
    sw_stream_open: (address, fn, ctx, socket) => Sw.run(() => {
        const url = Sw.required(address);
        const stream = socket ? new WebSocket(url) : new EventSource(Sw.url(url));
        const id = Sw.task(() => stream.close());
        if (socket) {
            stream.binaryType = 'arraybuffer';
            Sw.handles.get(id).socket = stream;
            stream.onclose = e => SwIO.emit(id, fn, ctx, 'close',
                {status: e.code, message: e.reason, error: e.wasClean ? 0 : Sw.NETWORK});
        }
        stream.onopen = () => SwIO.emit(id, fn, ctx, 'open', {}, false);
        stream.onerror = () => SwIO.emit(id, fn, ctx, 'error', {error: Sw.NETWORK},
            !socket && stream.readyState === EventSource.CLOSED);
        stream.onmessage = e => {
            const text = typeof e.data === 'string';
            SwIO.emit(id, fn, ctx, 'message', {
                bytes: text ? new TextEncoder().encode(e.data) : new Uint8Array(e.data),
                mime: text ? 'text/plain' : 'application/octet-stream', name: e.lastEventId
            }, false);
        };
        return id;
    }),
    sw_stream_send: (id, data, size, binary) => Sw.run(() => {
        const socket = Sw.handles.get(id)?.socket;
        if (!socket) Sw.fail(Sw.STALE);
        if (socket.readyState !== WebSocket.OPEN) Sw.fail(Sw.BUSY);
        const bytes = Sw.bytes(data, size);
        socket.send(binary ? bytes : new TextDecoder().decode(bytes));
    }),
    sw_rows_mount__deps: ['sw_client_rows_refresh', 'sw_client_rows_destroy', 'sw_sort'],
    sw_rows_mount: (id, state, height, overscan) => Sw.run(() => {
        const root = Sw.node(id);
        if (Sw.widgets.has(root)) Sw.fail(Sw.BUSY);
        const table = root instanceof HTMLTableElement;
        const body = table ? root.tBodies[0] || root.createTBody() : root;
        const viewport = table ? root.parentElement : root;
        if (height && !viewport) Sw.fail(Sw.MISSING);
        const widget = {
            kind: 'rows', state, body, table, viewport, height, overscan,
            refresh: () => _sw_client_rows_refresh(state, true),
            sort(column, desc) {
                const ptr = Sw.string(column);
                try { return _sw_sort(id, ptr, desc); }
                finally { _free(ptr); }
            },
            destroy() {
                if (height) {
                    viewport.removeEventListener('scroll', scroll);
                    widget.resize.disconnect();
                    cancelAnimationFrame(widget.scrollFrame);
                }
                _sw_client_rows_destroy(state);
            }
        };
        const scroll = () => {
            if (!widget.scrollFrame) widget.scrollFrame = requestAnimationFrame(() => {
                widget.scrollFrame = 0;
                if (Sw.widgets.get(root) === widget) _sw_client_rows_refresh(state, false);
            });
        };
        Sw.widgets.set(root, widget);
        if (height) {
            viewport.addEventListener('scroll', scroll, {passive: true});
            widget.resize = new ResizeObserver(scroll);
            widget.resize.observe(viewport);
        }
    }),
    sw_rows_state: id => Sw.run(() => {
        const widget = Sw.widgets.get(Sw.node(id));
        if (widget?.kind !== 'rows') Sw.fail(Sw.MISSING);
        return widget.state;
    }),
    sw_rows_render__deps: ['sw_client_rows_cell'],
    sw_rows_render: (id, count, column, descending, update) => Sw.run(() => {
        const root = Sw.node(id);
        const widget = Sw.widgets.get(root);
        const {body, table, viewport, height, overscan, state} = widget;
        const headings = table ? [...(root.tHead?.rows[root.tHead.rows.length - 1]?.cells || [])] : [];
        const sortKey = column && Sw.text(column);
        for (const th of headings) {
            if (th.id === sortKey) th.setAttribute('aria-sort', descending ? 'descending' : 'ascending');
            else th.removeAttribute('aria-sort');
        }
        const tag = table ? 'tr' : root.matches('ul,ol') ? 'li' : 'div';
        const columns = headings.length ? headings.map(th => th.id) : [''];
        const start = height ? Math.max(0, Math.floor(viewport.scrollTop / height) - overscan) : 0;
        const first = Math.min(start, count);
        const end = height ? Math.min(count, Math.ceil((viewport.scrollTop + viewport.clientHeight) / height) + overscan) : count;
        if (update >= 0 && (update < first || update >= end)) return;
        const fragment = document.createDocumentFragment();
        const spacer = size => {
            if (!size) return;
            const space = document.createElement(tag);
            space.setAttribute('aria-hidden', 'true');
            space.className = 'sw-spacer';
            if (table) space.insertCell().colSpan = columns.length;
            space.style.height = size * height + 'px';
            fragment.append(space);
        };
        const keys = columns.map(key => key ? Sw.string(key) : 0);
        const single = update >= 0 && widget.first === first && widget.end === end;
        try {
            if (!single) spacer(first);
            for (let index = single ? update : first; index < (single ? update + 1 : end); ++index) {
                const row = document.createElement(tag);
                fragment.append(row);
                if (height) row.style.height = height + 'px';
                for (const key of keys) {
                    const cell = table ? row.insertCell() : row;
                    const rc = _sw_client_rows_cell(state, Sw.id(cell), index, key);
                    if (rc < 0) Sw.fail(-rc);
                }
            }
            if (single) Sw.replaceNode(body.children[update - first + (first ? 1 : 0)], fragment);
            else {
                spacer(count - end);
                Sw.replace(body, fragment);
                widget.first = first;
                widget.end = end;
            }
        } finally {
            keys.forEach(key => _free(key));
            if (fragment.childElementCount) Sw.release(fragment);
        }
    }),
    $SwCalendar__deps: ['$Sw', '$SwIO', '$SwLocale', 'sw_client_calendar_destroy', 'sw_client_calendar_refresh',
        'sw_client_calendar_load', 'sw_client_calendar_input', 'sw_client_calendar_cancel',
        'sw_client_calendar_part', 'sw_client_calendar_working'],
    $SwCalendar: {
        minuteHeight: 1,
        minEventHeight: 18,
        gripHeight: 10,
        allDayRowHeight: 24,
        allDayItemHeight: 20,
        get(id) {
            const widget = Sw.widgets.get(Sw.node(id));
            if (widget?.kind !== 'calendar') Sw.fail(Sw.MISSING);
            return widget;
        },
        time(w, ms) {
            return Temporal.Instant.fromEpochMilliseconds(Math.trunc(ms)).toZonedDateTimeISO(w.timeZone);
        },
        fields(w, ms) {
            const value = this.time(w, ms);
            return { year: value.year, month: value.month, day: value.day, hour: value.hour, minute: value.minute };
        },
        fromFields(w, f) {
            const plain = Temporal.PlainDateTime.from({
                year: f.year, month: f.month, day: f.day, hour: f.hour || 0, minute: f.minute || 0
            });
            return plain.toZonedDateTime(w.timeZone, { disambiguation: 'compatible' }).epochMilliseconds;
        },
        minuteOf(w, ms) {
            const value = this.time(w, ms);
            return value.hour * 60 + value.minute;
        },
        plainMinutes(w, ms) {
            const f = this.fields(w, ms);
            return Date.UTC(f.year, f.month - 1, f.day, f.hour, f.minute) / 60000;
        },
        wallDuration(w, start, end) {
            return Math.round(this.plainMinutes(w, end) - this.plainMinutes(w, start));
        },
        addWallMinutes(w, start, minutes) {
            const f = this.fields(w, start);
            const d = new Date(Date.UTC(f.year, f.month - 1, f.day, f.hour, f.minute) + Math.round(minutes) * 60000);
            return this.fromFields(w, {
                year: d.getUTCFullYear(), month: d.getUTCMonth() + 1, day: d.getUTCDate(),
                hour: d.getUTCHours(), minute: d.getUTCMinutes()
            });
        },
        shiftDays(w, ms, days) {
            const f = this.fields(w, ms);
            const d = new Date(Date.UTC(f.year, f.month - 1, f.day + days, f.hour, f.minute));
            return this.fromFields(w, {
                year: d.getUTCFullYear(), month: d.getUTCMonth() + 1, day: d.getUTCDate(),
                hour: d.getUTCHours(), minute: d.getUTCMinutes()
            });
        },
        dayDelta(a, b) {
            return Math.round((Date.UTC(b.year, b.month - 1, b.day) - Date.UTC(a.year, a.month - 1, a.day)) / 86400000);
        },
        fromDayMinute(w, day, minute) {
            const value = Math.round(minute);
            const days = Math.floor(value / 1440);
            const remainder = value - days * 1440;
            const d = new Date(Date.UTC(day.fields.year, day.fields.month - 1, day.fields.day + days));
            return this.fromFields(w, {
                year: d.getUTCFullYear(), month: d.getUTCMonth() + 1, day: d.getUTCDate(),
                hour: Math.floor(remainder / 60), minute: remainder % 60
            });
        },
        clockMinute(minute) {
            const value = Math.max(0, Math.min(1440, Math.round(minute)));
            return String(Math.floor(value / 60)).padStart(2, '0') + ':' + String(value % 60).padStart(2, '0');
        },
        segment(w, day, start, end) {
            const from = Math.max(start, day.start);
            const to = Math.min(end, day.end);
            if (!(to > from)) return null;
            return {
                startMs: from,
                endMs: to,
                startMinute: from <= day.start ? 0 : this.minuteOf(w, from),
                endMinute: to >= day.end ? 1440 : this.minuteOf(w, to)
            };
        },
        viewOf(node) {
            const grid = node.closest?.('.sw-calendar');
            if (!grid) return 'week';
            if (grid.classList.contains('sw-agenda')) return 'agenda';
            if (grid.classList.contains('sw-month')) return 'month';
            if (grid.classList.contains('sw-day')) return 'day';
            return 'week';
        },
        part(w, container, kind, start, end, index, resource) {
            const rc = _sw_client_calendar_part(w.state, Sw.id(container), kind, start, end, index, resource);
            if (rc < 0) Sw.fail(-rc);
            return rc;
        },
        button(name) {
            const button = document.createElement('button');
            button.type = 'button';
            button.className = name;
            return button;
        },
        snapMinute(w, minute) {
            return Math.round(minute / w.snap) * w.snap;
        },
        hitDay(w, x, y, mode) {
            const days = w.days || [];
            for (const day of days) {
                const target = w.view === 'day' || w.view === 'week'
                    ? (mode === 'cell' ? day.root : day.body)
                    : day.root;
                if (!target) continue;
                const rect = target.getBoundingClientRect();
                if (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom) return { day, rect };
            }
            return null;
        },
        hitMinute(w, hit, y) {
            return w.axis.start + (y - hit.rect.top) / this.minuteHeight;
        },
        proposal(w, move, x, y) {
            const item = move.item;
            if (move.resize) {
                if (w.view === 'month' || w.view === 'agenda' || item.allDay) return null;
                const hit = this.hitDay(w, x, y, 'timed');
                if (!hit) return null;
                const minute = Math.max(0, Math.min(1440, this.snapMinute(w, this.hitMinute(w, hit, y))));
                if (move.edge === 'start') {
                    let start = this.fromDayMinute(w, hit.day, minute);
                    if (start >= item.end) return null;
                    if (this.wallDuration(w, start, item.end) < w.snap) start = this.addWallMinutes(w, item.end, -w.snap);
                    if (start >= item.end) return null;
                    return { start, end: item.end, resource: hit.day.resource };
                }
                let end = this.fromDayMinute(w, hit.day, minute);
                if (end <= item.start) return null;
                if (this.wallDuration(w, item.start, end) < w.snap) end = this.addWallMinutes(w, item.start, w.snap);
                if (end <= item.start) return null;
                return { start: item.start, end, resource: hit.day.resource };
            }
            if (w.view === 'month' || item.allDay) {
                const hit = this.hitDay(w, x, y, 'cell');
                if (!hit) return null;
                const days = this.dayDelta(move.originFields, hit.day.fields);
                return { start: this.shiftDays(w, item.start, days), end: this.shiftDays(w, item.end, days), resource: hit.day.resource };
            }
            const hit = this.hitDay(w, x, y, 'timed');
            if (!hit) return null;
            const duration = this.wallDuration(w, item.start, item.end);
            if (duration <= 0) return null;
            const minute = this.snapMinute(w, this.hitMinute(w, hit, y) - move.grabMinute);
            const startMinute = Math.max(0, Math.min(1440 - w.snap, minute));
            const start = this.fromDayMinute(w, hit.day, startMinute);
            return { start, end: this.addWallMinutes(w, start, duration), resource: hit.day.resource };
        },
        layoutAllDay(w, days, grid) {
            let maxRows = 0;
            for (const day of days) {
                const list = [];
                if (day.allday) for (const node of [...day.allday.children]) {
                    const item = w.links.get(node);
                    if (!item || !item.allDay) continue;
                    const seg = this.segment(w, day, item.start, item.end);
                    if (!seg) { node.hidden = true; continue; }
                    node.hidden = false;
                    list.push({ node, item, seg });
                }
                list.sort((a, b) => a.seg.startMinute - b.seg.startMinute || a.seg.endMinute - b.seg.endMinute ||
                    a.item.low - b.item.low || a.item.high - b.item.high);
                const laneEnd = [];
                for (const entry of list) {
                    let lane = laneEnd.findIndex(end => end <= entry.seg.startMinute);
                    if (lane < 0) { lane = laneEnd.length; laneEnd.push(0); }
                    laneEnd[lane] = entry.seg.endMinute;
                    entry.lane = lane;
                }
                maxRows = Math.max(maxRows, laneEnd.length);
                for (const entry of list) {
                    const { node, item, seg, lane } = entry;
                    node.style.top = `${lane * this.allDayRowHeight + 2}px`;
                    node.style.height = `${this.allDayItemHeight}px`;
                    node.style.insetInlineStart = '2px';
                    node.style.width = 'calc(100% - 4px)';
                    node.classList.toggle('sw-continuation', item.start < day.start);
                    node.classList.toggle('sw-continuation-end', item.end > day.end);
                    item.geom = { day, seg, top: lane * this.allDayRowHeight + 2, height: this.allDayItemHeight };
                }
            }
            const height = maxRows * this.allDayRowHeight;
            grid.style.setProperty('--sw-all-day-height', `${height}px`);
            grid.classList.toggle('sw-has-all-day', maxRows > 0);
        },
        buildAxis(w, grid, axis) {
            const old = grid.querySelector('.sw-time-axis');
            if (old) old.remove();
            const root = document.createElement('div');
            root.className = 'sw-time-axis';
            root.setAttribute('aria-hidden', 'true');
            const header = document.createElement('div');
            header.className = 'sw-time-axis-header';
            const allday = document.createElement('div');
            allday.className = 'sw-time-axis-allday';
            const body = document.createElement('div');
            body.className = 'sw-time-axis-body';
            const add = m => {
                const label = document.createElement('span');
                label.className = 'sw-time-label' + (m === axis.start ? ' sw-time-label-start' : '');
                label.style.top = `${(m - axis.start) * this.minuteHeight}px`;
                label.textContent = this.clockMinute(m);
                body.append(label);
            };
            add(axis.start);
            for (let m = Math.ceil(axis.start / 60) * 60; m < axis.end; m += 60) if (m !== axis.start) add(m);
            root.append(header, allday, body);
            grid.prepend(root);
        },
        buildSlots(w, day, axis) {
            day.slots.replaceChildren();
            day.slotList = [];
            const step = day.step || w.snap || 30;
            const weekday = this.time(w, day.start).dayOfWeek;
            for (let at = Math.floor(axis.start / step) * step; at < axis.end; at += step) {
                const viewStart = Math.max(at, axis.start);
                const viewEnd = Math.min(at + step, axis.end);
                if (viewEnd <= viewStart) continue;
                const slot = this.button('sw-slot');
                const ws = Math.max(0, Math.min(1440, at));
                const we = Math.max(0, Math.min(1440, at + step));
                slot.disabled = !_sw_client_calendar_working(w.state, day.resource, weekday, ws, we);
                slot.tabIndex = -1;
                slot.style.top = `${(viewStart - axis.start) * this.minuteHeight}px`;
                slot.style.height = `${Math.max(1, (viewEnd - viewStart) * this.minuteHeight)}px`;
                slot.setAttribute('aria-label', this.clockMinute(viewStart) + '–' + this.clockMinute(viewEnd));
                const start = this.fromDayMinute(w, day, viewStart);
                const end = this.fromDayMinute(w, day, viewEnd);
                if (!day.custom || !this.part(w, slot, 2, start, end, -1, day.resource))
                    slot.textContent = '';
                day.slots.append(slot);
                const info = {
                    start, end, resource: day.resource, disabled: slot.disabled, m: viewStart,
                    endMinute: viewEnd, day, index: day.slotList.length, node: slot
                };
                day.slotList.push(info);
                w.slots.set(slot, info);
            }
        },
        layoutTimed(w, day, axis) {
            const list = [];
            for (const node of [...day.events.children]) {
                const item = w.links.get(node);
                if (!item || item.allDay) continue;
                if (!Number.isFinite(item.start) || !Number.isFinite(item.end) || item.end <= item.start) {
                    node.hidden = true;
                    continue;
                }
                const seg = this.segment(w, day, item.start, item.end);
                if (!seg) { node.hidden = true; continue; }
                node.hidden = false;
                const top = (seg.startMinute - axis.start) * this.minuteHeight;
                const height = Math.max((seg.endMinute - seg.startMinute) * this.minuteHeight, this.minEventHeight);
                item.geom = { day, seg, top, height, start: item.start, end: item.end };
                list.push({ node, item, seg, top, height, visualTop: top, visualBottom: top + height });
            }
            list.sort((a, b) => a.seg.startMinute - b.seg.startMinute || a.seg.endMinute - b.seg.endMinute ||
                a.item.low - b.item.low || a.item.high - b.item.high);
            const clusters = [];
            let current = [];
            let clusterEnd = -Infinity;
            for (const entry of list) {
                if (current.length && entry.visualTop >= clusterEnd) {
                    clusters.push(current);
                    current = [];
                    clusterEnd = -Infinity;
                }
                current.push(entry);
                clusterEnd = Math.max(clusterEnd, entry.visualBottom);
            }
            if (current.length) clusters.push(current);
            for (const cluster of clusters) {
                const laneEnd = [];
                for (const entry of cluster) {
                    let lane = laneEnd.findIndex(end => end <= entry.visualTop);
                    if (lane < 0) { lane = laneEnd.length; laneEnd.push(0); }
                    laneEnd[lane] = entry.visualBottom;
                    entry.lane = lane;
                }
                const lanes = laneEnd.length;
                for (const entry of cluster) {
                    const { node, item, seg, top, height, lane } = entry;
                    node.style.top = `${top}px`;
                    node.style.height = `${height}px`;
                    node.style.insetInlineStart = `calc(${lane * 100 / lanes}% + 2px)`;
                    node.style.width = `calc(${100 / lanes}% - 4px)`;
                    node.classList.toggle('sw-continuation', item.start < day.start);
                    node.classList.toggle('sw-continuation-end', item.end > day.end);
                    if (item.grips) {
                        for (const [edge, grip] of Object.entries(item.grips)) {
                            if (!grip) continue;
                            grip.style.top = `${edge === 'start' ? top : Math.max(top, top + height - this.gripHeight)}px`;
                            grip.style.insetInlineStart = node.style.insetInlineStart;
                            grip.style.width = node.style.width;
                            grip.style.height = `${this.gripHeight}px`;
                        }
                        const startText = this.clockMinute(this.minuteOf(w, item.start));
                        const endText = this.clockMinute(this.minuteOf(w, item.end));
                        const text = [item.title, startText + '–' + endText].filter(Boolean).join(' ');
                        for (const [edge, grip] of Object.entries(item.grips)) {
                            if (!grip) continue;
                            const label = edge === 'start' ? w.resizeStartLabel : w.resizeEndLabel;
                            grip.setAttribute('aria-label', text ? label + ' ' + text : label);
                        }
                    }
                }
            }
        },
        layoutMonth(w, days) {
            for (const day of days) {
                const items = [];
                for (const node of [...day.root.children]) {
                    if (!node.classList.contains('sw-item')) continue;
                    const item = w.links.get(node);
                    if (!item) continue;
                    const seg = this.segment(w, day, item.start, item.end);
                    if (!seg) { node.hidden = true; continue; }
                    node.hidden = false;
                    node.classList.toggle('sw-continuation', item.start < day.start);
                    node.classList.toggle('sw-continuation-end', item.end > day.end);
                    item.geom = { day, seg, start: item.start, end: item.end };
                    items.push({ node, item, seg });
                }
                items.sort((a, b) => a.seg.startMinute - b.seg.startMinute || a.seg.endMinute - b.seg.endMinute ||
                    a.item.low - b.item.low || a.item.high - b.item.high);
                for (const { node } of items) day.root.append(node);
            }
        },
        layoutAgenda(w, days) {
            for (const day of days) {
                const items = [];
                for (const node of [...day.root.children]) {
                    if (!node.classList.contains('sw-item')) continue;
                    const item = w.links.get(node);
                    if (!item) continue;
                    const seg = this.segment(w, day, item.start, item.end);
                    if (!seg) { node.hidden = true; continue; }
                    node.hidden = false;
                    node.classList.toggle('sw-continuation', item.start < day.start);
                    node.classList.toggle('sw-continuation-end', item.end > day.end);
                    item.geom = { day, seg, start: item.start, end: item.end };
                    items.push({ node, item, seg });
                }
                items.sort((a, b) => a.item.start - b.item.start || a.item.end - b.item.end ||
                    a.item.low - b.item.low || a.item.high - b.item.high);
                for (const { node, item, seg } of items) {
                    day.root.append(node);
                    if (item.allDay) {
                        const time = node.querySelector('time');
                        if (time && !item.custom) time.remove();
                    } else {
                        const time = node.querySelector('time');
                        if (time) {
                            time.dateTime = new Date(seg.startMs).toISOString();
                            time.textContent = this.clockMinute(seg.startMinute) + '–' + this.clockMinute(seg.endMinute);
                        }
                    }
                }
            }
        },
        layoutTimeGrid(w, grid, days) {
            let start = 1440, end = 0;
            for (const day of days) {
                start = Math.min(start, day.from);
                end = Math.max(end, day.until);
            }
            for (const day of days) {
                for (const node of day.events.children) {
                    const item = w.links.get(node);
                    if (!item || item.allDay) continue;
                    if (!Number.isFinite(item.start) || !Number.isFinite(item.end) || item.end <= item.start) continue;
                    const seg = this.segment(w, day, item.start, item.end);
                    if (!seg) continue;
                    start = Math.min(start, seg.startMinute);
                    end = Math.max(end, seg.endMinute);
                }
            }
            start = Math.max(0, Math.min(1440, start));
            end = Math.max(0, Math.min(1440, end));
            if (end <= start) end = Math.min(1440, start + 60);
            const axis = { start, end, minutes: end - start };
            w.axis = axis;
            grid.style.setProperty('--sw-axis-minutes', String(axis.minutes));
            grid.style.setProperty('--sw-minute-height', `${this.minuteHeight}px`);
            this.layoutAllDay(w, days, grid);
            this.buildAxis(w, grid, axis);
            for (const day of days) {
                day.body.style.height = `${axis.minutes * this.minuteHeight}px`;
                this.buildSlots(w, day, axis);
                this.layoutTimed(w, day, axis);
            }
            let roving = null;
            for (const day of days) for (const slot of day.slotList) {
                slot.node.tabIndex = -1;
                if (!roving && !slot.disabled) roving = slot.node;
            }
            if (roving) roving.tabIndex = 0;
            w.roving = roving;
        },
        layout(w, grid) {
            const view = grid.classList.contains('sw-agenda') ? 'agenda' :
                grid.classList.contains('sw-month') ? 'month' :
                grid.classList.contains('sw-day') ? 'day' : 'week';
            w.view = view;
            const entries = [];
            for (const root of grid.querySelectorAll('.sw-date, .sw-resource')) {
                const day = w.slots.get(root);
                if (day?.day) {
                    day.root = root;
                    entries.push(day);
                }
            }
            w.days = entries;
            for (let i = 0; i < entries.length; ++i) entries[i].index = i;
            if (view === 'day' || view === 'week') this.layoutTimeGrid(w, grid, entries);
            else if (view === 'month') this.layoutMonth(w, entries);
            else this.layoutAgenda(w, entries);
        },
        mount(id, state, zone, locale, source, selector, movable, snap) {
            if (!globalThis.Temporal?.Instant) Sw.fail(Sw.UNSUPPORTED);
            const root = Sw.node(id);
            if (Sw.widgets.has(root)) Sw.fail(Sw.BUSY);
            const timeZone = zone ? Sw.required(zone) : Intl.DateTimeFormat().resolvedOptions().timeZone;
            const override = locale ? Sw.required(locale) : null;
            const url = source ? Sw.url(Sw.required(source), true) : null;
            const css = selector ? Sw.required(selector) : 'a[href]';
            root.matches(css);
            const controller = new AbortController();
            const w = {
                kind: 'calendar', state, root, timeZone, url, css, movable, snap,
                slots: new WeakMap(), links: new WeakMap(), grips: new WeakMap(), changes: new Set(),
                days: [], axis: { start: 0, end: 1440 }, view: '', roving: null,
                localize() {
                    const lang = override || SwLocale.language(root);
                    const catalog = SwLocale.catalog(root);
                    if (w.language === lang && w.catalog === catalog) return;
                    const redraw = !!w.language;
                    w.day = new Intl.DateTimeFormat(lang, { timeZone, dateStyle: 'medium' });
                    w.clock = new Intl.DateTimeFormat(lang, { timeZone, hourCycle: 'h23', hour: '2-digit', minute: '2-digit' });
                    w.language = lang;
                    w.catalog = catalog;
                    w.resizeStartLabel = SwLocale.translate(catalog, lang, 'Resize start');
                    w.resizeEndLabel = SwLocale.translate(catalog, lang, 'Resize end');
                    if (redraw) _sw_client_calendar_refresh(state);
                },
                refresh() {
                    if (w.url) return w.load();
                    return _sw_client_calendar_refresh(state);
                },
                destroy() {
                    controller.abort();
                    if (w.frame) cancelAnimationFrame(w.frame);
                    Sw.cancel(w.request);
                    for (const handle of w.changes) Sw.cancel(handle);
                    _sw_client_calendar_destroy(state);
                }
            };
            w.localize();
            Sw.widgets.set(root, w);
            const on = (type, fn) => root.addEventListener(type, fn, { signal: controller.signal });
            const onWindow = (type, fn) =>
                window.addEventListener(type, fn, { signal: controller.signal });
            const itemAt = node => {
                const grip = node.closest?.('.sw-resize');
                if (grip) return w.grips.get(grip);
                return w.links.get(node.closest?.('.sw-item'));
            };
            const input = (item, resource, resize, start, end, activate, whole) => {
                if (Sw.widgets.get(root) !== w || (item && (!item.node.isConnected || !root.contains(item.node)))) return false;
                return _sw_client_calendar_input(state, item ? Sw.id(item.node) : 0, item?.low || 0, item?.high || 0,
                    resource, resize, start, end, activate, whole);
            };
            let drag = null;
            let suppress = false;
            const clearVisual = (move, restoreGeometry) => {
                if (!move) return;
                if (move.frame) { cancelAnimationFrame(move.frame); move.frame = 0; }
                if (!move.active) return;
                const node = move.item.node;
                if (node) {
                    node.style.removeProperty('transform');
                    node.style.removeProperty('z-index');
                    node.style.removeProperty('pointer-events');
                    node.style.removeProperty('transition');
                    node.style.removeProperty('will-change');
                    node.classList.remove('sw-dragging');
                    if (restoreGeometry && move.geometry) {
                        for (const [prop, value] of Object.entries(move.geometry)) {
                            if (value) node.style.setProperty(prop, value);
                            else node.style.removeProperty(prop);
                        }
                    }
                }
                if (move.grips) for (const grip of move.grips) grip.style.removeProperty('visibility');
                root.classList.remove('sw-drag-active');
            };
            const cancelDrag = restore => {
                if (!drag) return;
                const move = drag;
                drag = null;
                try { root.releasePointerCapture?.(move.pointerId); } catch {}
                clearVisual(move, restore !== false);
            };
            const edgeScroll = move => {
                const shell = root.closest('.calendar-shell') || root.parentElement;
                if (!shell) return;
                const rect = shell.getBoundingClientRect();
                const edge = 36;
                let dy = 0, dx = 0;
                if (move.lastY < rect.top + edge) dy = move.lastY - (rect.top + edge);
                else if (move.lastY > rect.bottom - edge) dy = move.lastY - (rect.bottom - edge);
                if (move.lastX < rect.left + edge) dx = move.lastX - (rect.left + edge);
                else if (move.lastX > rect.right - edge) dx = move.lastX - (rect.right - edge);
                if (!dx && !dy) return;
                shell.scrollTop = Math.max(0, shell.scrollTop + Math.sign(dy) * Math.min(18, Math.abs(dy)));
                shell.scrollLeft = Math.max(0, shell.scrollLeft + Math.sign(dx) * Math.min(18, Math.abs(dx)));
                if (!move.frame) move.frame = requestAnimationFrame(() => {
                    move.frame = 0;
                    if (drag === move) edgeScroll(move);
                });
            };
            on('click', e => {
                if (suppress) { e.preventDefault(); return; }
                if (e.ctrlKey || e.metaKey || e.altKey || e.shiftKey || e.defaultPrevented) return;
                if (e.target.closest('.sw-resize')) return;
                const item = itemAt(e.target);
                if (item) {
                    if (input(item, item.resource, false, item.start, item.end, true, false)) e.preventDefault();
                    return;
                }
                if (e.target.closest('.sw-slot')) {
                    const slot = w.slots.get(e.target.closest('.sw-slot'));
                    if (slot && !slot.disabled) input(null, slot.resource, false, slot.start, slot.end, true, false);
                    return;
                }
                if (e.target.closest('.sw-date-label')) {
                    const section = e.target.closest('.sw-date, .sw-resource');
                    const day = section ? w.slots.get(section) : null;
                    if (day?.day) input(null, day.resource, false, day.start, day.end, true, true);
                    return;
                }
                if (w.view === 'month' && e.target.closest('.sw-date')) {
                    const day = w.slots.get(e.target.closest('.sw-date'));
                    if (day?.day) input(null, day.resource, false, day.start, day.end, true, true);
                }
            });
            on('keydown', e => {
                if (e.key === 'Escape') { if (drag) { cancelDrag(true); e.preventDefault(); } return; }
                const grip = e.target.closest?.('.sw-resize');
                const item = itemAt(e.target);
                const direction = ['ArrowUp', 'ArrowLeft'].includes(e.key) ? -1 :
                                  ['ArrowDown', 'ArrowRight'].includes(e.key) ? 1 : 0;
                if (item && direction && (grip || e.altKey)) {
                    if (w.view === 'agenda') return;
                    const resize = !!grip || e.shiftKey;
                    if (resize && (w.view === 'month' || item.allDay)) return;
                    if (!resize && !w.movable) return;
                    let start = item.start, end = item.end;
                    if (resize) {
                        const edge = grip && grip.classList.contains('sw-resize-start') ? 'start' : 'end';
                        if (edge === 'start') start = this.addWallMinutes(w, start, direction * w.snap);
                        else end = this.addWallMinutes(w, end, direction * w.snap);
                        if (start >= end || this.wallDuration(w, start, end) < w.snap) return;
                    } else if (w.view === 'month' || item.allDay) {
                        const days = direction;
                        start = this.shiftDays(w, start, days);
                        end = this.shiftDays(w, end, days);
                    } else if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
                        start = this.addWallMinutes(w, start, direction * w.snap);
                        end = this.addWallMinutes(w, end, direction * w.snap);
                    } else {
                        const days = e.key === 'ArrowLeft' ? -1 : 1;
                        start = this.shiftDays(w, start, days);
                        end = this.shiftDays(w, end, days);
                    }
                    if (input(item, item.resource, resize, start, end, false, false)) e.preventDefault();
                } else if (e.target.matches('.sw-slot') && (direction || e.key === 'Home' || e.key === 'End')) {
                    const info = w.slots.get(e.target);
                    if (!info) return;
                    const list = info.day.slotList || [];
                    const dayIndex = w.days.indexOf(info.day);
                    let target = null;
                    if (e.key === 'Home') target = list.find(s => !s.disabled);
                    else if (e.key === 'End') {
                        for (let i = list.length - 1; i >= 0; --i) if (!list[i].disabled) { target = list[i]; break; }
                    } else if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
                        for (let i = info.index + direction; list[i]; i += direction) {
                            if (!list[i].disabled) { target = list[i]; break; }
                        }
                    } else {
                        const rtl = getComputedStyle(root).direction === 'rtl';
                        const step = (e.key === 'ArrowRight' ? 1 : -1) * (rtl ? -1 : 1);
                        for (let di = dayIndex + step; w.days[di]; di += step) {
                            const other = w.days[di].slotList || [];
                            target = other.find(s => s.m === info.m && !s.disabled) || other.find(s => !s.disabled);
                            if (target) break;
                        }
                    }
                    if (target) {
                        if (w.roving) w.roving.tabIndex = -1;
                        target.node.tabIndex = 0;
                        w.roving = target.node;
                        target.node.focus();
                    }
                    e.preventDefault();
                }
            });
            on('dragstart', e => { if (drag) e.preventDefault(); });
            on('pointerdown', e => {
                if (drag) cancelDrag(true);
                suppress = false;
                const item = itemAt(e.target);
                const gripTarget = e.target.closest?.('.sw-resize');
                const resize = !!gripTarget;
                if (!item || item.readOnly || item.change || e.button !== 0 || !e.isPrimary) return;
                if (w.view === 'agenda') return;
                if (resize && (w.view === 'month' || item.allDay || !item.gripList?.length)) return;
                if (!resize && !w.movable) return;
                const mode = w.view === 'month' ? 'cell' : (resize || !item.allDay) ? 'timed' : 'cell';
                const origin = this.hitDay(w, e.clientX, e.clientY, mode);
                if (!origin) return;
                let grabMinute = 0;
                if (!item.allDay && w.view !== 'month' && !resize) {
                    const seg = this.segment(w, origin.day, item.start, item.end);
                    if (seg) grabMinute = this.hitMinute(w, origin, e.clientY) - seg.startMinute;
                }
                drag = {
                    item, resize, edge: gripTarget?.classList.contains('sw-resize-start') ? 'start' :
                        gripTarget ? 'end' : null,
                    x: e.clientX, y: e.clientY, lastX: e.clientX, lastY: e.clientY,
                    pointerId: e.pointerId, pointerType: e.pointerType,
                    originDay: origin.day, originFields: origin.day.fields, grabMinute,
                    active: false, geometry: null, grips: item.gripList || [], frame: 0
                };
            });
            onWindow('pointermove', e => {
                if (!drag || e.pointerId !== drag.pointerId) return;
                if (e.pointerType !== 'touch' && e.buttons === 0) { cancelDrag(true); return; }
                if (!drag.item.node.isConnected) { cancelDrag(true); return; }
                if (!drag.active) {
                    if (Math.hypot(e.clientX - drag.x, e.clientY - drag.y) < 5) return;
                    drag.active = true;
                    try { root.setPointerCapture(e.pointerId); } catch {}
                    const node = drag.item.node;
                    node.style.zIndex = '10';
                    node.style.transition = 'none';
                    if (drag.resize) {
                        drag.geometry = { top: node.style.top, height: node.style.height };
                    } else {
                        node.style.pointerEvents = 'none';
                        node.style.willChange = 'transform';
                    }
                    node.classList.add('sw-dragging');
                    for (const grip of drag.grips) grip.style.visibility = 'hidden';
                    root.classList.add('sw-drag-active');
                }
                drag.lastX = e.clientX;
                drag.lastY = e.clientY;
                if (drag.resize) {
                    const proposal = this.proposal(w, drag, e.clientX, e.clientY);
                    if (proposal) {
                        const seg = this.segment(w, drag.originDay, proposal.start, proposal.end);
                        if (seg) {
                            const top = (seg.startMinute - w.axis.start) * this.minuteHeight;
                            const height = Math.max((seg.endMinute - seg.startMinute) * this.minuteHeight, this.minEventHeight);
                            drag.item.node.style.top = `${top}px`;
                            drag.item.node.style.height = `${height}px`;
                        }
                    }
                } else {
                    drag.item.node.style.transform =
                        `translate3d(${e.clientX - drag.x}px, ${e.clientY - drag.y}px, 0)`;
                }
                edgeScroll(drag);
            });
            onWindow('pointercancel', e => { if (drag && e.pointerId === drag.pointerId) cancelDrag(true); });
            onWindow('blur', () => cancelDrag(true));
            on('lostpointercapture', () => { if (drag) cancelDrag(true); });
            onWindow('pointerup', e => {
                if (!drag || e.pointerId !== drag.pointerId) return;
                const move = drag;
                drag = null;
                if (!move.active) { clearVisual(move, true); return; }
                suppress = true;
                setTimeout(() => { suppress = false; }, 0);
                const proposal = this.proposal(w, move, e.clientX, e.clientY);
                const handled = proposal &&
                    input(move.item, proposal.resource, move.resize, proposal.start, proposal.end, false, false);
                if (move.frame) { cancelAnimationFrame(move.frame); move.frame = 0; }
                root.classList.remove('sw-drag-active');
                const pending = handled && root.contains(move.item.node) && move.item.node.hasAttribute('aria-busy');
                if (!pending) clearVisual(move, true);
            });
        }
    },
    sw_calendar_now: () => Date.now(),
    sw_calendar_mount: (...args) => Sw.run(() => SwCalendar.mount(...args)),
    sw_calendar_state: id => Sw.run(() => SwCalendar.get(id).state),
    sw_calendar_drop: id => Sw.run(() => Sw.drop(SwCalendar.get(id).root)),
    sw_calendar_modified: id => Sw.run(() => { Sw.cancel(SwCalendar.get(id).request); }),
    sw_calendar_commit: (id, grid) => Sw.run(() => {
        const w = SwCalendar.get(id);
        const gridNode = Sw.node(grid);
        const previousView = w.view;
        const active = document.activeElement;
        const grip = active?.closest?.('.sw-resize');
        const activeItem = w.grips.get(grip) || w.links.get(active);
        const activeEdge = grip ? (grip.classList.contains('sw-resize-start') ? 'start' : 'end') : null;
        const shell = w.root.closest('.calendar-shell');
        const scrollTop = shell ? shell.scrollTop : 0;
        const scrollLeft = shell ? shell.scrollLeft : 0;
        SwCalendar.layout(w, gridNode);
        Sw.replace(w.root, gridNode);
        if (shell) {
            if (previousView !== w.view && previousView) {
                shell.scrollLeft = 0;
                if (w.view === 'day' || w.view === 'week') {
                    let minute = w.days[0]?.from ?? w.axis.start;
                    const now = Date.now();
                    const today = w.days.find(day => now >= day.start && now < day.end);
                    if (today) {
                        const nowMinute = SwCalendar.minuteOf(w, now);
                        if (nowMinute > minute) minute = nowMinute;
                    }
                    shell.scrollTop = Math.max(0, (minute - w.axis.start) * SwCalendar.minuteHeight - 20);
                } else shell.scrollTop = 0;
            } else {
                shell.scrollTop = scrollTop;
                shell.scrollLeft = scrollLeft;
                if (!previousView && (w.view === 'day' || w.view === 'week')) {
                    let minute = w.days[0]?.from ?? w.axis.start;
                    const now = Date.now();
                    const today = w.days.find(day => now >= day.start && now < day.end);
                    if (today) {
                        const nowMinute = SwCalendar.minuteOf(w, now);
                        if (nowMinute > minute) minute = nowMinute;
                    }
                    shell.scrollTop = Math.max(0, (minute - w.axis.start) * SwCalendar.minuteHeight - 20);
                }
            }
        }
        if (!activeItem || Sw.widgets.get(w.root) !== w) return;
        for (const node of w.root.querySelectorAll('.sw-item')) {
            const current = w.links.get(node);
            if (current?.low === activeItem.low && current.high === activeItem.high) {
                const control = activeEdge && current.grips?.[activeEdge] ? current.grips[activeEdge] : node;
                control.focus({ preventScroll: true });
                break;
            }
        }
    }),
    sw_calendar_url: href => Sw.run(() => { Sw.url(Sw.required(href)); }),
    sw_calendar_clock: (id, time) => Sw.run(() => {
        const local = SwCalendar.time(SwCalendar.get(id), time);
        return local.dayOfWeek * 1440 + local.hour * 60 + local.minute;
    }),
    sw_calendar_dates: (id, anchor, months, days, week, month, dates, count, weekday) => Sw.run(() => {
        const w = SwCalendar.get(id);
        let date = SwCalendar.time(w, anchor).toPlainDate();
        if (week) date = date.subtract({ days: (date.dayOfWeek - week + 7) % 7 });
        if (month) date = date.with({ day: 1 });
        date = date.add({ months, days });
        if (month) count = date.daysInMonth;
        HEAP32[weekday >> 2] = date.dayOfWeek;
        for (let i = 0; i <= count; ++i)
            HEAPF64[(dates >> 3) + i] = date.add({ days: i }).toZonedDateTime(w.timeZone).epochMilliseconds;
        return count;
    }),
    sw_calendar_collect: (id, content) => Sw.run(() => {
        const w = SwCalendar.get(id);
        w.sources = Sw.node(content, Node).querySelectorAll(w.css);
        return w.sources.length;
    }),
    sw_calendar_node: (id, index, start, end) => Sw.run(() => {
        const w = SwCalendar.get(id);
        const node = w.sources[index];
        if (index + 1 === w.sources.length) w.sources = null;
        if (start) {
            const times = node.querySelectorAll('time[datetime]');
            if (times.length !== 2) Sw.fail(Sw.CONTENT);
            try {
                HEAPF64[start >> 3] = Temporal.Instant.from(times[0].dateTime).epochMilliseconds;
                HEAPF64[end >> 3] = Temporal.Instant.from(times[1].dateTime).epochMilliseconds;
            } catch { Sw.fail(Sw.CONTENT); }
        }
        return Sw.id(node);
    }),
    sw_calendar_day: (id, section, start, end, step, from, until, resource, name, custom) => Sw.run(() => {
        const w = SwCalendar.get(id);
        const root = Sw.node(section);
        const label = SwCalendar.button('sw-date-label');
        root.append(label);
        if (!custom || !SwCalendar.part(w, label, 0, start, end, -1, resource)) label.textContent = w.day.format(start);
        if (name) {
            const heading = document.createElement('div');
            heading.className = 'sw-resource-label';
            root.append(heading);
            if (!custom || !SwCalendar.part(w, heading, 1, start, end, -1, resource)) heading.textContent = Sw.text(name);
        }
        const day = { day: true, start, end, resource, from, until, step, custom, fields: SwCalendar.fields(w, start) };
        w.slots.set(root, day);
        if (!step) return;
        const lane = document.createElement('div');
        lane.className = 'sw-all-day-lane';
        const body = document.createElement('div');
        body.className = 'sw-day-body';
        const slots = document.createElement('div');
        slots.className = 'sw-slot-layer';
        const events = document.createElement('div');
        events.className = 'sw-event-layer';
        body.append(slots, events);
        root.append(lane, body);
        Object.assign(day, { allday: lane, body, slots, events });
    }),
    sw_calendar_place: (id, section, index, low, high, source, start, end, title, href, classes, allDay,
                        readOnly, continuation, change, resize, edited, custom) => Sw.run(() => {
        const w = SwCalendar.get(id);
        const root = Sw.node(section);
        const day = w.slots.get(root);
        if (!day?.day || !Number.isFinite(start) || !Number.isFinite(end) || !(end > start)) return;
        const view = SwCalendar.viewOf(root);
        const first = Math.max(start, day.start), last = Math.min(end, day.end);
        if (!(last > first)) return;
        const node = source ? Sw.node(source).cloneNode(true) : href ? document.createElement('a') : SwCalendar.button('');
        if (continuation) {
            node.removeAttribute('id');
            node.querySelectorAll('[id]').forEach(el => el.removeAttribute('id'));
        }
        if (href) node.href = Sw.text(href);
        if (classes) node.className = Sw.text(classes);
        node.classList.add('sw-item');
        node.classList.toggle('sw-continuation', !!continuation);
        node.classList.toggle('sw-all-day', !!allDay);
        if (change) node.setAttribute('aria-busy', 'true');
        if (!readOnly && w.movable) node.style.touchAction = 'none';
        const item = {
            node, low, high, resource: day.resource, start, end, allDay, readOnly, change, custom,
            title: title ? Sw.text(title) : '', grips: null, gripList: [], geom: null
        };
        w.links.set(node, item);
        const host = day.events && !allDay ? day.events : day.allday && allDay ? day.allday : root;
        host.append(node);
        if (!custom || !SwCalendar.part(w, node, 3, first, last, index, day.resource)) {
            if (!source) {
                node.textContent = title ? Sw.text(title) : '';
                if (view === 'agenda' && !allDay) node.prepend(document.createElement('time'));
            } else if (edited) {
                node.querySelectorAll('time[datetime]').forEach((time, i) => {
                    const value = i ? end : start;
                    time.dateTime = new Date(value).toISOString();
                    time.textContent = w.clock.format(value);
                });
            }
        }
        if (resize && !allDay && (view === 'day' || view === 'week')) {
            item.grips = {};
            const addGrip = edge => {
                const grip = SwCalendar.button('sw-resize sw-resize-' + edge);
                grip.style.touchAction = 'none';
                if (change) grip.style.visibility = 'hidden';
                if (!custom || !SwCalendar.part(w, grip, 4, first, last, index, day.resource)) grip.textContent = '↕';
                w.grips.set(grip, item);
                host.append(grip);
                item.grips[edge] = grip;
                item.gripList.push(grip);
            };
            if (start >= day.start && start < day.end) addGrip('start');
            if (end <= day.end && end > day.start) addGrip('end');
        }
    }),
    sw_calendar_request: (id, start, end, fn, ctx) => Sw.run(() => {
        const w = SwCalendar.get(id);
        if (!w.url) return;
        const url = new URL(w.url);
        url.searchParams.set('start_ms', start);
        url.searchParams.set('end_ms', end);
        w.load = () => {
            if (w.changes.size) Sw.fail(Sw.BUSY);
            w.request = SwIO.request(url, {mode: 'same-origin'}, 0, 0, w.root, content => {
                try {
                    const rc = _sw_client_calendar_load(w.state, Sw.id(content));
                    if (rc < 0) Sw.fail(-rc);
                } finally { w.sources = null; }
            }, (handle, result) => SwIO.emit(handle, fn, ctx, 'calendar', result));
            return 1;
        };
        return w.load();
    }),
    sw_calendar_change: (id, item) => Sw.run(() => {
        const w = SwCalendar.get(id);
        const current = w.links.get(Sw.node(item));
        if (!current) Sw.fail(Sw.STALE);
        const mark = (active, handle) => {
            for (const node of w.root.querySelectorAll('.sw-item')) {
                const value = w.links.get(node);
                if (!value || (active ? value.low !== current.low || value.high !== current.high : value.change !== handle)) continue;
                value.change = active ? handle : 0;
                if (active) node.setAttribute('aria-busy', 'true');
                else node.removeAttribute('aria-busy');
                for (const grip of value.gripList || []) grip.style.visibility = active ? 'hidden' : '';
            }
        };
        const handle = Sw.task(() => {
            w.changes.delete(handle);
            mark(false, handle);
            _sw_client_calendar_cancel(w.state, handle);
        }, w.root);
        w.changes.add(handle);
        Sw.handles.get(handle).calendar = w;
        mark(true, handle);
        return handle;
    }),
    sw_calendar_pending: handle => Sw.run(() => Sw.handles.get(handle)?.calendar?.state || Sw.fail(Sw.STALE)),

};

for (const name of Object.keys(SyphaxBrowser)) {
    if (name.startsWith('sw_') && !name.endsWith('__deps')) {
        const deps = SyphaxBrowser[name + '__deps'] ||= [];
        deps.push('$Sw');
        if (name.startsWith('sw_calendar_')) deps.push('$SwCalendar');
    }
}
addToLibrary(SyphaxBrowser);

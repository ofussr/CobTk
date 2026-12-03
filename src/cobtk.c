/* CobTk core: one Tcl/Tk interpreter, owned by the calling GUI thread. */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tcl.h>
#include <tk.h>

#define CTK_OK 0
#define CTK_ERROR 1
#define CTK_BUFFER_TOO_SMALL 2
#define CTK_EVENT_COMMAND 1
#define CTK_ROOT 0
#if TCL_MAJOR_VERSION >= 9
typedef Tcl_Size CtkSize;
#else
typedef int CtkSize;
#endif

typedef enum { LABEL, BUTTON, ENTRY, CHECKBUTTON, FRAME } CtkType;
typedef struct { int id; CtkType type; char *path; } CtkWidget;
typedef struct CtkEvent { int id, widget, type; struct CtkEvent *next; } CtkEvent;
static Tcl_Interp *interp;
static CtkWidget *widgets;
static size_t count, capacity;
static int next_id = 1, shutting_down, event_failed;
static CtkEvent *first, *last;
static char *last_error;
static const char *fallback_error;

static char *duplicate(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}
static void save_error(const char *s) {
    char *p = duplicate(s);
    free(last_error);
    last_error = p;
    fallback_error = p ? NULL : "CobTk: unable to allocate error message";
}
static int fail(const char *s) { save_error(s); return CTK_ERROR; }
static void clear_error(void) { free(last_error); last_error = NULL; fallback_error = NULL; }
static int ready(void) { return interp && !shutting_down ? CTK_OK : fail("CobTk is not initialized"); }
static int valid_text(const char *s, int n) {
    return n >= 0 && (s || n == 0) ? CTK_OK : fail("Invalid text address or byte length");
}
static Tcl_Obj *str(const char *s) { return Tcl_NewStringObj(s, -1); }
static Tcl_Obj *bytes(const char *s, int n) { return Tcl_NewStringObj(s ? s : "", n); }
static Tcl_Obj *num(int n) { return Tcl_NewIntObj(n); }
static int eval(int n, Tcl_Obj **v) {
    int i, rc;
    for (i = 0; i < n; ++i) Tcl_IncrRefCount(v[i]);
    if (ready() != CTK_OK) rc = CTK_ERROR;
    else if (Tcl_EvalObjv(interp, n, v, TCL_EVAL_DIRECT) != TCL_OK)
        rc = fail(Tcl_GetStringResult(interp));
    else rc = CTK_OK;
    for (i = 0; i < n; ++i) Tcl_DecrRefCount(v[i]);
    return rc;
}
#define RUN(...) eval((int)(sizeof((Tcl_Obj *[]){__VA_ARGS__}) / sizeof(Tcl_Obj *)), (Tcl_Obj *[]){__VA_ARGS__})

/* The active registry is sorted by ID. IDs never alias old handles, while
   destroyed records release their paths and do not consume active slots. */
static size_t locate(int id) {
    size_t lo = 0, hi = count;
    while (lo < hi) { size_t m = lo + (hi-lo)/2; if (widgets[m].id < id) lo = m+1; else hi = m; }
    return lo;
}
static CtkWidget *lookup(int id) {
    size_t i = locate(id);
    return i < count && widgets[i].id == id ? &widgets[i] : NULL;
}
static CtkWidget *require_widget(int id) {
    CtkWidget *w;
    if (ready() != CTK_OK) return NULL;
    w = lookup(id);
    if (!w) fail("Invalid or destroyed widget ID");
    return w;
}
static int reserve(void) {
    if (count < capacity) return CTK_OK;
    size_t n = capacity ? capacity * 2 : 32;
    if (n < capacity || n > SIZE_MAX / sizeof(*widgets)) return fail("Widget registry too large");
    CtkWidget *p = realloc(widgets, n * sizeof(*widgets));
    if (!p) return fail("Cannot grow widget registry");
    widgets = p; capacity = n; return CTK_OK;
}
static void remove_widget(int id) {
    size_t i = locate(id);
    if (i == count || widgets[i].id != id) return;
    free(widgets[i].path);
    memmove(widgets+i, widgets+i+1, (count-i-1)*sizeof(*widgets));
    --count;
}
static void variable_name(int id, char out[48]) { snprintf(out, 48, "::cobtk_value_%d", id); }
static void forget(int id) {
    CtkWidget *w = lookup(id);
    if (!w) return;
    int has_variable = w->type == ENTRY || w->type == CHECKBUTTON;
    remove_widget(id);
    if (has_variable && interp && !shutting_down) {
        char var[48]; variable_name(id, var);
        Tcl_UnsetVar(interp, var, TCL_GLOBAL_ONLY);
    }
}
static void destroy_notice(ClientData data, XEvent *event) {
    if (event->type == DestroyNotify) forget((int)(intptr_t)data);
}

static void clear_events(void) {
    while (first) { CtkEvent *e = first; first = e->next; free(e); }
    last = NULL; event_failed = 0;
}
static int enqueue(int id, int widget) {
    CtkEvent *e = malloc(sizeof(*e));
    if (!e) { event_failed = 1; return fail("Cannot allocate GUI event"); }
    *e = (CtkEvent){id, widget, CTK_EVENT_COMMAND, NULL};
    if (last) last->next = e; else first = e;
    last = e; return CTK_OK;
}
static int emit(ClientData data, Tcl_Interp *ip, int argc, Tcl_Obj *const argv[]) {
    int id, widget;
    (void)data;
    if (argc != 3) { Tcl_WrongNumArgs(ip, 1, argv, "eventId widgetId"); return TCL_ERROR; }
    if (Tcl_GetIntFromObj(ip, argv[1], &id) != TCL_OK || Tcl_GetIntFromObj(ip, argv[2], &widget) != TCL_OK) return TCL_ERROR;
    if (enqueue(id, widget) != CTK_OK) { Tcl_SetObjResult(ip, str("Cannot allocate GUI event")); return TCL_ERROR; }
    return TCL_OK;
}
static Tcl_Obj *callback(int id, int widget) {
    Tcl_Obj *v[] = {str("cobtk_emit"), num(id), num(widget)};
    return Tcl_NewListObj(3, v);
}
static int copy_out(const char *s, CtkSize n, char *out, int cap, int *length) {
    if (cap < 0 || !length || (!out && cap != 0)) return fail("Invalid output buffer or capacity");
    if (n > INT_MAX) return fail("Text exceeds the supported integer length");
    *length = (int)n;
    if (cap < n) return CTK_BUFFER_TOO_SMALL;
    if (n) memcpy(out, s, (size_t)n);
    return CTK_OK;
}

/* The portable Windows distribution has bin/ and lib/ below its root.
   Prefer its own script libraries, without changing global environment
   variables or relying on the current working directory. */
#ifdef _WIN32
static int use_bundled_libraries(Tcl_Interp *ip) {
    static const char script[] =
        "set ::cobtk_bundle [file dirname [file dirname [info nameofexecutable]]]\n"
        "if {[file isfile [file join $::cobtk_bundle .cobtk-portable]]} {\n"
        "    set ::tcl_library [file join $::cobtk_bundle lib tcl" TCL_VERSION "]\n"
        "    set ::tk_library [file join $::cobtk_bundle lib tk" TK_VERSION "]\n"
        "    if {![file isfile [file join $::tcl_library init.tcl]] || "
        "![file isfile [file join $::tk_library tk.tcl]]} {\n"
        "        error {CobTk: portable Tcl/Tk script libraries are missing}\n"
        "    }\n"
        "}\n"
        "unset ::cobtk_bundle\n";
    return Tcl_EvalEx(ip, script, -1, TCL_EVAL_GLOBAL);
}
#endif

int ctk_init(void) {
    if (interp) {
        if (ready()) return CTK_ERROR;
        return Tk_MainWindow(interp) ? CTK_OK : fail("Root window is closed; call CTK-SHUTDOWN before reinitializing");
    }
    clear_error();
    Tcl_FindExecutable("cobtk");
    interp = Tcl_CreateInterp();
    if (!interp) return fail("Cannot create Tcl interpreter");
    if (
#ifdef _WIN32
        use_bundled_libraries(interp) != TCL_OK ||
#endif
        Tcl_Init(interp) != TCL_OK || Tk_Init(interp) != TCL_OK) {
        save_error(Tcl_GetStringResult(interp)); Tcl_DeleteInterp(interp); interp = NULL; return CTK_ERROR;
    }
    if (!Tcl_CreateObjCommand(interp, "cobtk_emit", emit, NULL, NULL)) {
        save_error(Tcl_GetStringResult(interp)); Tcl_DeleteInterp(interp); interp = NULL; return CTK_ERROR;
    }
    return CTK_OK;
}
void ctk_shutdown(void) {
    shutting_down = 1;
    if (interp) Tcl_DeleteInterp(interp);
    interp = NULL;
    while (count) free(widgets[--count].path);
    free(widgets); widgets = NULL; capacity = 0;
    clear_events(); clear_error(); shutting_down = 0;
    /* Keep IDs monotonic across reinitialization to reject stale handles. */
}
int ctk_set_title(const char *s, int n) {
    if (ready() || valid_text(s,n)) return CTK_ERROR;
    return RUN(str("wm"),str("title"),str("."),bytes(s,n));
}
int ctk_set_window_size(int w, int h) {
    if (ready()) return CTK_ERROR;
    if (w <= 0 || h <= 0) return fail("Window dimensions must be positive");
    return RUN(str("wm"),str("geometry"),str("."),Tcl_ObjPrintf("%dx%d",w,h));
}
int ctk_set_resizable(int h, int v) {
    if (ready()) return CTK_ERROR;
    return RUN(str("wm"),str("resizable"),str("."),num(h!=0),num(v!=0));
}

static int create(int parent, CtkType type, const char *s, int n, int event) {
    const char *base = "";
    CtkWidget *p;
    char suffix[32], var[48];
    char *path;
    int id, rc, has_variable = type == ENTRY || type == CHECKBUTTON;
    Tk_Window window;
    if (ready() || valid_text(s,n)) return -1;
    if (parent != CTK_ROOT) {
        p = require_widget(parent);
        if (!p) return -1;
        if (p->type != FRAME) { fail("Parent must be a container"); return -1; }
        base = p->path;
    } else if (!Tk_MainWindow(interp)) { fail("Root window is closed"); return -1; }
    if (next_id == INT_MAX) { fail("Widget ID space exhausted"); return -1; }
    if (reserve()) return -1;
    id = next_id++;
    snprintf(suffix,sizeof(suffix),".ctk%d",id);
    if (strlen(base) > SIZE_MAX-strlen(suffix)-1) { fail("Widget path too long"); return -1; }
    path = malloc(strlen(base)+strlen(suffix)+1);
    if (!path) { fail("Cannot allocate widget path"); return -1; }
    strcpy(path,base); strcat(path,suffix);
    variable_name(id,var);
    if (has_variable) {
        rc = type == ENTRY ? RUN(str("set"),str(var),bytes(s,n)) : RUN(str("set"),str(var),num(0));
        if (rc) { free(path); return -1; }
    }
    switch (type) {
        case LABEL: rc = RUN(str("ttk::label"),str(path),str("-text"),bytes(s,n)); break;
        case BUTTON: rc = RUN(str("ttk::button"),str(path),str("-text"),bytes(s,n),str("-command"),callback(event,id)); break;
        case ENTRY: rc = RUN(str("ttk::entry"),str(path),str("-textvariable"),str(var)); break;
        case CHECKBUTTON: rc = RUN(str("ttk::checkbutton"),str(path),str("-text"),bytes(s,n),str("-variable"),str(var),str("-command"),callback(event,id)); break;
        case FRAME: rc = RUN(str("ttk::frame"),str(path)); break;
        default: rc = fail("Unknown widget type"); break;
    }
    if (rc) { if (has_variable) Tcl_UnsetVar(interp,var,TCL_GLOBAL_ONLY); free(path); return -1; }
    window = Tk_NameToWindow(interp,path,Tk_MainWindow(interp));
    if (!window) {
        save_error(Tcl_GetStringResult(interp));
        /* Best-effort rollback, without replacing the original diagnostic. */
        Tcl_Obj *v[] = {str("destroy"),str(path)};
        Tcl_IncrRefCount(v[0]); Tcl_IncrRefCount(v[1]);
        Tcl_EvalObjv(interp,2,v,TCL_EVAL_DIRECT);
        Tcl_DecrRefCount(v[0]); Tcl_DecrRefCount(v[1]);
        if (has_variable) Tcl_UnsetVar(interp,var,TCL_GLOBAL_ONLY);
        free(path); return -1;
    }
    widgets[count++] = (CtkWidget){id,type,path};
    Tk_CreateEventHandler(window,StructureNotifyMask,destroy_notice,(ClientData)(intptr_t)id);
    return id;
}
int ctk_create_label_in(int p,const char *s,int n) { return create(p,LABEL,s,n,0); }
int ctk_create_button_in(int p,const char *s,int n,int e) { return create(p,BUTTON,s,n,e); }
int ctk_create_entry_in(int p,const char *s,int n) { return create(p,ENTRY,s,n,0); }
int ctk_create_checkbutton_in(int p,const char *s,int n,int e) { return create(p,CHECKBUTTON,s,n,e); }
int ctk_create_frame(int p) { return create(p,FRAME,"",0,0); }
int ctk_create_label(const char *s,int n) { return ctk_create_label_in(0,s,n); }
int ctk_create_button(const char *s,int n,int e) { return ctk_create_button_in(0,s,n,e); }
int ctk_create_entry(const char *s,int n) { return ctk_create_entry_in(0,s,n); }
int ctk_create_checkbutton(const char *s,int n,int e) { return ctk_create_checkbutton_in(0,s,n,e); }

int ctk_pack(int id) {
    CtkWidget *w = require_widget(id); if (!w) return CTK_ERROR;
    return RUN(str("pack"),str(w->path),str("-padx"),num(12),str("-pady"),num(8));
}
int ctk_grid(int id,int row,int col) {
    CtkWidget *w = require_widget(id); if (!w) return CTK_ERROR;
    if (row<0 || col<0) return fail("Grid row and column must be nonnegative");
    return RUN(str("grid"),str(w->path),str("-row"),num(row),str("-column"),num(col),str("-padx"),num(8),str("-pady"),num(6));
}
int ctk_set_text(int id,const char *s,int n) {
    CtkWidget *w = require_widget(id); char var[48];
    if (!w || valid_text(s,n)) return CTK_ERROR;
    if (w->type == FRAME) return fail("Frame does not have text");
    if (w->type == ENTRY) { variable_name(id,var); return RUN(str("set"),str(var),bytes(s,n)); }
    return RUN(str(w->path),str("configure"),str("-text"),bytes(s,n));
}
int ctk_get_text(int id,char *out,int cap,int *n) {
    CtkWidget *w = require_widget(id); int rc; CtkSize len; const char *s;
    if (!w) return CTK_ERROR;
    if (w->type == FRAME) return fail("Frame does not have text");
    if (cap<0 || !n || (!out && cap)) return fail("Invalid output buffer or capacity");
    rc = w->type == ENTRY ? RUN(str(w->path),str("get")) : RUN(str(w->path),str("cget"),str("-text"));
    if (rc) return rc;
    s = Tcl_GetStringFromObj(Tcl_GetObjResult(interp),&len);
    return copy_out(s,len,out,cap,n);
}
int ctk_set_checked(int id,int checked) {
    CtkWidget *w = require_widget(id); char var[48];
    if (!w) return CTK_ERROR;
    if (w->type != CHECKBUTTON) return fail("Widget is not a checkbutton");
    variable_name(id,var); return RUN(str("set"),str(var),num(checked!=0));
}
int ctk_get_checked(int id,int *checked) {
    CtkWidget *w = require_widget(id); char var[48];
    if (!w) return CTK_ERROR;
    if (w->type != CHECKBUTTON || !checked) return fail("Invalid checkbutton or output address");
    variable_name(id,var);
    if (RUN(str("set"),str(var))) return CTK_ERROR;
    if (Tcl_GetBooleanFromObj(interp,Tcl_GetObjResult(interp),checked)!=TCL_OK) return fail(Tcl_GetStringResult(interp));
    return CTK_OK;
}
int ctk_set_enabled(int id,int enabled) {
    CtkWidget *w = require_widget(id); if (!w) return CTK_ERROR;
    return RUN(str(w->path),str("state"),str(enabled?"!disabled":"disabled"));
}
int ctk_focus(int id) {
    CtkWidget *w = require_widget(id); if (!w) return CTK_ERROR;
    return RUN(str("focus"),str(w->path));
}
int ctk_destroy(int id) {
    CtkWidget *w = require_widget(id); if (!w) return CTK_ERROR;
    int rc = RUN(str("destroy"),str(w->path));
    if (!rc) forget(id); /* DestroyNotify normally already removed it. */
    return rc;
}
int ctk_get_last_error(char *out,int cap,int *n) {
    const char *s = last_error ? last_error : fallback_error ? fallback_error : interp ? "" : "CobTk is not initialized";
    /* A bad diagnostic request must not replace the error being queried. */
    if (cap<0 || !n || (!out && cap)) return CTK_ERROR;
    return copy_out(s,(CtkSize)strlen(s),out,cap,n);
}
int ctk_next_event_ex(int *id,int *widget,int *type,int *running) {
    if (!id || !widget || !type || !running) return fail("Invalid event output address");
    *id = *widget = *type = *running = 0;
    if (ready()) return CTK_ERROR;
    while (!first && !event_failed && Tk_MainWindow(interp)) Tcl_DoOneEvent(TCL_ALL_EVENTS);
    if (first) {
        CtkEvent *e = first; first = e->next; if (!first) last = NULL;
        *id = e->id; *widget = e->widget; *type = e->type; *running = 1;
        free(e); return CTK_OK;
    }
    if (event_failed) { event_failed=0; return fail("A GUI event was lost because memory allocation failed"); }
    return CTK_OK;
}
int ctk_next_event(int *id) {
    int widget,type,running;
    return ctk_next_event_ex(id,&widget,&type,&running) == CTK_OK ? running : 0;
}

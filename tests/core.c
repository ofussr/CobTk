/* White-box integration tests; not part of the production library. */
#include <assert.h>
#include "../src/cobtk.c"

static void text_is(int id, const char *expected, int size) {
    char buf[64]; int n = -1;
    assert(size <= (int)sizeof(buf));
    assert(ctk_get_text(id,buf,sizeof(buf),&n)==CTK_OK);
    assert(n==size && memcmp(buf,expected,(size_t)size)==0);
}
static void has_error(const char *fragment) {
    char buf[1024]; int n=0;
    assert(ctk_get_last_error(buf,sizeof(buf)-1,&n)==CTK_OK);
    buf[n]=0; assert(strstr(buf,fragment)!=NULL);
}
static void invoke(int id) {
    CtkWidget *w=lookup(id); assert(w);
    assert(RUN(str(w->path),str("invoke"))==CTK_OK);
}
static void event_is(int id,int widget) {
    int e,w,t,r;
    assert(ctk_next_event_ex(&e,&w,&t,&r)==CTK_OK);
    assert(r==1 && e==id && w==widget && t==CTK_EVENT_COMMAND);
}
int main(void) {
    int f,g,b,c,e,n,v,r,t,w,old,root_button,i;
    char tiny[2]={'X','Y'};
    assert(ctk_set_title("a",1)==CTK_ERROR); has_error("not initialized");
    if (ctk_init()!=CTK_OK) { char err[2048]; ctk_get_last_error(err,sizeof(err)-1,&n); err[n]=0; fprintf(stderr,"init: %s\n",err); return 1; }
    assert(ctk_set_title("test",4)==CTK_OK);
    assert(ctk_set_title("x",-1)==CTK_ERROR); has_error("byte length");
    assert(ctk_create_button("x",-1,1)==-1);
    f=ctk_create_frame(CTK_ROOT); assert(f>0); assert(ctk_pack(f)==CTK_OK);
    g=ctk_create_frame(f); assert(g>0); assert(ctk_grid(g,0,0)==CTK_OK);
    b=ctk_create_button_in(g,"Push",4,0); assert(b>0);
    c=ctk_create_checkbutton_in(g,"Check",5,22); assert(c>0);
    e=ctk_create_entry_in(g,"a\xc3\xa9",3); assert(e>0);
    assert(ctk_pack(b)==CTK_OK && ctk_pack(c)==CTK_OK && ctk_pack(e)==CTK_OK);
    assert(ctk_create_frame(b)==-1); has_error("container");
    assert(ctk_create_label_in(-9,"x",1)==-1);
    assert(ctk_get_text(e,tiny,2,&n)==CTK_BUFFER_TOO_SMALL && n==3 && tiny[0]=='X' && tiny[1]=='Y');
    text_is(e,"a\xc3\xa9",3);
    assert(ctk_set_enabled(e,0)==CTK_OK);
    assert(ctk_set_text(e,"{} $ [] ;",9)==CTK_OK); text_is(e,"{} $ [] ;",9);
    assert(ctk_set_text(e,NULL,0)==CTK_OK); text_is(e,"",0);
    assert(ctk_set_checked(c,1)==CTK_OK && ctk_get_checked(c,&v)==CTK_OK && v==1);
    invoke(b); invoke(c); invoke(b);
    assert(ctk_get_checked(c,&v)==CTK_OK && v==0);
    event_is(0,b); event_is(22,c); event_is(0,b);
    root_button=ctk_create_button("legacy",6,51); assert(root_button>0); invoke(root_button);
    assert(ctk_next_event(&n)==1 && n==51);
    assert(ctk_destroy(f)==CTK_OK);
    assert(!lookup(f) && !lookup(g) && !lookup(b) && !lookup(c) && !lookup(e));
    { char var[48]; int exists;
      variable_name(c,var); assert(RUN(str("info"),str("exists"),str(var))==CTK_OK);
      assert(Tcl_GetBooleanFromObj(interp,Tcl_GetObjResult(interp),&exists)==TCL_OK && !exists);
      variable_name(e,var); assert(RUN(str("info"),str("exists"),str(var))==CTK_OK);
      assert(Tcl_GetBooleanFromObj(interp,Tcl_GetObjResult(interp),&exists)==TCL_OK && !exists);
    }
    assert(ctk_set_text(e,"x",1)==CTK_ERROR); has_error("destroyed");
    old=e;
    for(i=0;i<4200;i++) { e=ctk_create_label("x",1); assert(e>0); assert(ctk_destroy(e)==CTK_OK); }
    assert(count==1 && !lookup(old));
    /* Force registry growth; then destroy a whole subtree. */
    f=ctk_create_frame(0); assert(f>0);
    for(i=0;i<100;i++) assert(ctk_create_label_in(f,"x",1)>0);
    assert(count==102); assert(ctk_destroy(f)==CTK_OK); assert(count==1);
    /* Exercise actual Tk event-loop wakeup, not just an already-filled queue. */
    assert(RUN(str("after"),num(1),callback(77,root_button))==CTK_OK);
    event_is(77,root_button);
    invoke(root_button);
    assert(RUN(str("destroy"),str("."))==CTK_OK);
    assert(count==0);
    event_is(51,root_button);
    assert(ctk_next_event_ex(&n,&w,&t,&r)==CTK_OK && r==0);
    assert(ctk_create_frame(0)==-1);
    ctk_shutdown(); assert(ctk_init()==CTK_OK);
    e=ctk_create_entry("abc",3); assert(e>old && e>root_button);
    ctk_shutdown(); ctk_shutdown();
    puts("PASS: registry, hierarchy, FIFO, legacy API, text, diagnostics, shutdown");
    return 0;
}

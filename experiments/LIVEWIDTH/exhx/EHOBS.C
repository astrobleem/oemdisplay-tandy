/* Small lab witness, separate from the read-only production diagnostic.
 * Uses in-mode software panning only, never invokes a mode switch. */
#define WINVER 0x0300
#include <windows.h>
#include "EHTXN.H"
#ifdef EH_TEST_LAYOUT
#include "EHPRIV.H"
#endif
int eh_observe(EH_VIEW *);
int PASCAL EHStandalone(HINSTANCE,HINSTANCE,LPSTR,int);
static HFILE lf;
static int good=1;
static void check(char *name,int yes)
{
    char b[96];
    int n=wsprintf(b,"%s=%d\r\n",(LPSTR)name,yes!=0);
    if(_lwrite(lf,b,(UINT)n)!=(UINT)n || !yes)good=0;
}

#ifdef EH_TEST_LAYOUT
static HDC first;
static EH_GDI initial;
static EH_USER initial_user;
static int cache(int initial_phase)
{
    HDC fresh;
    EH_GDI first_row,fresh_row,wrong_gdi;
    EH_USER user,wrong_user;
    int a,b,u,both,good_bounds,wrong;
    char line[160];
    int n;
    if(!first)return 0;
    fresh=GetDC(0);
    if(!fresh)return 0;
    a=eh_gdi_sample(first,640,256,&first_row);
    b=eh_gdi_sample(fresh,640,256,&fresh_row);
    u=eh_user_sample(640,256,&user);
    n=wsprintf(line,"OBS LAYOUT phase_first=%d status=%d,%d,%d\r\n",initial_phase,a,b,u);
    if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
    both=a==EH_LAYOUT_MATCH && b==EH_LAYOUT_MATCH && u==EH_LAYOUT_MATCH;
    good_bounds=both && first!=fresh && first_row.object!=fresh_row.object &&
       first_row.dc==(WORD)first && fresh_row.dc==(WORD)fresh &&
       first_row.mm_w==480 && first_row.mm_h==230 &&
       first_row.planes==4 && first_row.bits==1 &&
       fresh_row.table==first_row.table && fresh_row.segment==first_row.segment &&
       first_row.w==user.w && first_row.h==user.h;
    wrong=eh_gdi_sample(fresh,640,200,&wrong_gdi)==EH_LAYOUT_WRONG_SIZE &&
        eh_user_sample(640,200,&wrong_user)==EH_LAYOUT_WRONG_SIZE &&
        wrong_gdi.w==640 && wrong_gdi.h==256 && wrong_user.w==640 && wrong_user.h==256;
    if(good_bounds){
        n=wsprintf(line,"OBS CACHE w=%u h=%u gdi=%04x held=%04x fresh=%04x caps=%04x user=%04x region=%04x\r\n",
            user.w,user.h,first_row.segment,first_row.object,fresh_row.object,first_row.table,user.segment,user.region);
        if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
        if(initial_phase) { initial=first_row;initial_user=user; }
        else good_bounds=first_row.object==initial.object && first_row.table==initial.table &&
            first_row.segment==initial.segment && user.segment==initial_user.segment &&
            user.region==initial_user.region;
    }
    return ReleaseDC(0,fresh) && good_bounds && wrong;
}
typedef int (FAR PASCAL *SelectVisibility)(HDC,HRGN);
typedef int (FAR PASCAL *StackVisibility)(HDC);
static FARPROC fixture_export(LPCSTR name,WORD ordinal)
{
    HMODULE g=GetModuleHandle("GDI");
    FARPROC p=g?GetProcAddress(g,name):0;
    return p && p==GetProcAddress(g,MAKEINTRESOURCE(ordinal)) ? p : 0;
}
static int model_box(const RECT *r,int x,int y,int x2,int y2)
{
    return r->left==x && r->top==y && r->right==x2 && r->bottom==y2;
}
static int context_case(char *name,unsigned want,EH_CONTEXT *o)
{
    char line[145];
    int n,ok;
    if(!eh_dc_context(first,640,256,o)){
        check(name,0);
        return 0;
    }
    n=wsprintf(line,"OBS CONTEXT %s=%u level=%u saved=%u app=%u raw=%u vis_save=%u shapes=%d,%d\r\n",
               (LPSTR)name,o->flags,o->level,(o->saved!=0),(o->app!=0),
               (o->flags&EH_CTX_RAW)!=0,(o->saved_vis!=0),o->vis_shape,o->clip_shape);
    if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
    ok=o->flags==want;
    check(name,ok);
    return ok;
}
static void contexts(void)
{
    EH_CONTEXT t;
    HDC baseline_other;
    EH_CONTEXT other;
    HRGN full=0,cross=0,hole=0,raw=0;
    SelectVisibility select_vis;
    StackVisibility save_vis,restore_vis;
    int state,second;
    if(!context_case("CTX_DEFAULT",0,&t))return;
    select_vis=(SelectVisibility)fixture_export("SELECTVISRGN",105);
    save_vis=(StackVisibility)fixture_export("SAVEVISRGN",129);
    restore_vis=(StackVisibility)fixture_export("RESTOREVISRGN",130);
    check("CTX_BOUND_EXPORTS",select_vis && save_vis && restore_vis);
    if(!select_vis || !save_vis || !restore_vis)return;
    full=CreateRectRgn(0,0,640,256);
    cross=CreateRectRgn(288,170,482,245);
    hole=CreateRectRgn(13,17,32,34);
    raw=CreateRectRgn(0,0,640,256);
    check("CTX_REGIONS",full && cross && hole && raw);
    if(!full || !cross || !hole || !raw)goto done;
    check("CTX_SELECT_FULL",SelectClipRgn(first,full)==SIMPLEREGION);
    if(context_case("CTX_APP_SAME_BOUNDS",EH_CTX_APP,&t)){
        check("CTX_APP_FULL_PUBLIC",
              model_box(&t.application,0,0,640,256) && model_box(&t.effective,0,0,640,256));
    }
    check("CTX_SELECT_CROSS",SelectClipRgn(first,cross)==SIMPLEREGION);
    if(context_case("CTX_APP_CROSS",EH_CTX_APP,&t)){
        check("CTX_CROSS_PUBLIC",model_box(&t.application,288,170,482,245) &&
              model_box(&t.effective,288,170,482,245) &&
              PtVisible(first,481,244) && !PtVisible(first,482,244) &&
              !PtVisible(first,480,245));
    }
    state=SaveDC(first);
    second=state?SaveDC(first):0;
    check("CTX_DOUBLE_SAVED",state && second);
    if(state && second && context_case("CTX_APP_AND_SAVE",EH_CTX_APP|EH_CTX_SAVE_DC,&t))
        check("CTX_LEVEL_3_NOT_RAW",t.level==3 && t.saved && t.app &&
              model_box(&t.visible,0,0,640,256));
    if(state)check("CTX_DOUBLE_RESTORE",RestoreDC(first,state)!=0);
    context_case("CTX_RESTORED_APP",EH_CTX_APP,&t);
    check("CTX_CLEAR_APP",SelectClipRgn(first,0)==SIMPLEREGION);
    context_case("CTX_CLEAR_DEFAULT",0,&t);
    state=SaveDC(first);
    check("CTX_PLAIN_SAVE",state!=0);
    if(!state)goto done;
    if(context_case("CTX_PLAIN_SAVED_DC",EH_CTX_SAVE_DC,&t))
        check("CTX_LEVEL_2_NO_APP",t.level==2 && t.saved && !t.app);
    check("CTX_PLAIN_RESTORE",RestoreDC(first,state)!=0);
    if(!context_case("CTX_AFTER_PLAIN_RESTORE",0,&t))goto done;
    /* Undocumented visibility calls are verified from the observed chain,
     * not treated as BOOL. On stock Win3.0 the first save can return zero
     * while it has in fact installed a saved visible-region link. */
    state=save_vis(first);
    if(!context_case("CTX_SAVED_VIS_ONLY",EH_CTX_SAVE_VIS,&t)) {
        /* Only unwind this fixture's own possibly created context. */
        restore_vis(first);
        goto done;
    }
    if(state==0)check("CTX_ZERO_RETURN_HAS_LINK",t.saved_vis!=0);
    restore_vis(first);
    if(!context_case("CTX_AFTER_RESTORE_VIS",0,&t))goto done;
    /* Setter calls here act only on this fixture's own screen DC; the
     * diagnostic reader never calls them or writes private records. */
    check("CTX_MAKE_HOLE",CombineRgn(raw,raw,hole,RGN_DIFF)==COMPLEXREGION);
    check("CTX_SELECT_HOLE",select_vis(first,raw)>0);
    if(context_case("CTX_RAW_SAME_BOUNDS",EH_CTX_RAW,&t))
        check("CTX_RAW_POINT",model_box(&t.visible,0,0,640,256) &&
              model_box(&t.effective,0,0,640,256) &&
              !PtVisible(first,16,20) && PtVisible(first,40,20));
    baseline_other=GetDC(0);
    check("CTX_FRESH_IS_UNCHANGED",baseline_other && baseline_other!=first &&
        eh_dc_context(baseline_other,640,256,&other) && !other.flags &&
        PtVisible(baseline_other,16,20));
    if(baseline_other)check("CTX_FRESH_RELEASE",ReleaseDC(0,baseline_other)!=0);
    check("CTX_RESET_RAW",select_vis(first,full)>0);
    context_case("CTX_FINAL_DEFAULT",0,&t);
    check("CTX_FINAL_POINT",PtVisible(first,16,20)!=0);
done:
    if(full)DeleteObject(full);
    if(cross)DeleteObject(cross);
    if(raw)DeleteObject(raw);
    if(hole)DeleteObject(hole);
}
static EH_BACKING original_back;
static int known_back;
static int backsample(int capture)
{
    EH_BACKING q;
    char line[150];
    int n;
    if(!eh_hpxy_backing(&q)){
        n=wsprintf(line,"OBS BACKING_FAIL stage=%u code_bytes=%04x allocations=%lu,%lu\r\n",eh_back_stage,eh_back_code_size,eh_back_data_a,eh_back_data_b);
        _lwrite(lf,line,(UINT)n);
        return 0;
    }
    if(capture){original_back=q;known_back=1;}
    n=wsprintf(line,"OBS BACKING module=%04x code=%04x main=%04x/%04x/%lu tail=%04x/%04x/%lu\r\n",
               q.module,q.entry_seg,q.main_handle,q.main_seg,q.main_bytes,q.tail_handle,q.tail_seg,q.tail_bytes);
    if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
    return known_back && q.module==original_back.module && q.entry_seg==original_back.entry_seg &&
        q.main_handle==original_back.main_handle && q.main_seg==original_back.main_seg &&
        q.tail_handle==original_back.tail_handle && q.tail_seg==original_back.tail_seg;
}
static int has_dc(const EH_CENSUS *s,HDC d)
{
    unsigned i;
    for(i=0;i<EH_DCE_SLOTS;i++)if(s->slots[i].refs && s->slots[i].hdc==(WORD)d)return 1;
    return 0;
}
static int all_screen(const EH_CENSUS *s)
{
    unsigned i,c=0;
    EH_CONTEXT state;
    for(i=0;i<EH_DCE_SLOTS;i++){
        const EH_DCE *r=&s->slots[i];
        if(r->refs && r->flags==0x41 && !r->target && !r->paired) {
            if(!eh_dc_context((HDC)r->hdc,640,256,&state))return 0;
            ++c;
        }
    }
    return c==s->screen;
}
static void census(void)
{
    HDC a=0,b=0,m=0,explicit_display=0;
    EH_CENSUS start,during,after;
    int native_other,tracked;
    if(!first || !eh_user_dces(&start) || !has_dc(&start,first)){
        check("DCE_START",0);
        return;
    }
    check("DCE_START",1);
    a=GetDC(0);
    b=GetDC(0);
    m=CreateCompatibleDC(first);
    check("DCE_FIXTURE",a && b && m && a!=b && a!=first && b!=first);
    if(!a || !b || !m)goto done;
    tracked=eh_user_dces(&during) && during.screen==start.screen+2 &&
        has_dc(&during,first) && has_dc(&during,a) && has_dc(&during,b) && !has_dc(&during,m);
    check("DCE_THREE_TRACKED",tracked);
    if(!tracked)goto done;
    check("DCE_SCREEN_CONTEXTS",all_screen(&during));
    /* USER's screen-cache observation cannot imply all GDI display DCs. */
    explicit_display=CreateDC("DISPLAY",0,0,0);
    native_other=explicit_display && GetDeviceCaps(explicit_display,TECHNOLOGY)==DT_RASDISPLAY &&
        GetDeviceCaps(explicit_display,HORZRES)==640 && GetDeviceCaps(explicit_display,VERTRES)==256;
    check("DCE_EXPLICIT_PATH_TEST",!explicit_display || native_other);
    if(native_other){
        EH_GDI from_user,from_gdi;
        check("DCE_EXPLICIT_DISPLAY_UNLISTED",eh_user_dces(&after) &&
            after.screen==during.screen && !has_dc(&after,explicit_display));
        if(eh_gdi_sample(first,640,256,&from_user)==EH_LAYOUT_MATCH &&
           eh_gdi_sample(explicit_display,640,256,&from_gdi)==EH_LAYOUT_MATCH){
            char line[100];
            int n=wsprintf(line,"OBS DCE_EXPLICIT user_obj=%04x explicit_obj=%04x user_caps=%04x explicit_caps=%04x\r\n",
                from_user.object,from_gdi.object,from_user.table,from_gdi.table);
            _lwrite(lf,line,(UINT)n);
        }
    }
    else check("DCE_NO_EXPLICIT_DISPLAY",explicit_display==0);
done:
    if(explicit_display)check("DCE_EXPLICIT_DELETE",DeleteDC(explicit_display)!=0);
    if(m)check("DCE_MEMORY_DELETE",DeleteDC(m)!=0);
    if(b)check("DCE_B_RELEASE",ReleaseDC(0,b)!=0);
    if(a)check("DCE_A_RELEASE",ReleaseDC(0,a)!=0);
    check("DCE_BASELINE_RETURN",eh_user_dces(&after) && after.screen==start.screen &&
        has_dc(&after,first) && !has_dc(&after,a) && !has_dc(&after,b));
}
static int inventory(char *tag,EH_GDI_INVENTORY *o)
{
    char line[160];
    int n;
    int ok=eh_gdi_inventory(first,o);
    if(ok)
        n=wsprintf(line,"OBS INVENTORY %s tables=%u slots=%u active=%u target=%04x candidates=%u allocator=%04x\r\n",
            (LPSTR)tag,o->tables,o->slots,o->allocated,o->target_caps,o->count,o->allocator_flags);
    else n=wsprintf(line,"OBS INVENTORY %s refused=%u alloc=%04x,%04x,%04x init=%04x,%04x\r\n",(LPSTR)tag,eh_inventory_stage,eh_alloc_len,eh_alloc_handle,eh_alloc_seg,eh_init_len,eh_init_handle);
    if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
    if(!ok && tag[4]=='B'){
        n=wsprintf(line,"OBS KERNEL_BOUNDS alloc_map=%08lx alloc_bytes=%lu init_map=%08lx init_bytes=%lu\r\n",
            eh_alloc_mapped,eh_alloc_bound,eh_init_mapped,eh_init_bound);
        if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
        check("GDI_UNKNOWN_CODE_BLOCK_REFUSED",eh_inventory_stage==2 || eh_inventory_stage==20);
    }
    check(tag,ok);
    return ok;
}
static const EH_GDI_DCOBJ *candidate(const EH_GDI_INVENTORY *s,HDC h)
{
    unsigned i;
    for(i=0;i<s->count;i++)if(s->items[i].handle==(WORD)h)return &s->items[i];
    return 0;
}
static int inventory_subset(const EH_GDI_INVENTORY *a,const EH_GDI_INVENTORY *b)
{
    const EH_GDI_DCOBJ *p,*q;
    unsigned i;
    if(a->count>b->count || a->target_caps!=b->target_caps)return 0;
    for(i=0;i<a->count;i++){
        p=&a->items[i];q=candidate(b,(HDC)p->handle);
        if(!q || p->object!=q->object || p->flags!=q->flags)return 0;
    }
    return 1;
}
static int inventory_same(const EH_GDI_INVENTORY *a,const EH_GDI_INVENTORY *b)
{
    return a->count==b->count && inventory_subset(a,b);
}
static void gdi_inventory_fixture(void)
{
    EH_GDI_INVENTORY before,during,after;
    EH_CENSUS user;
    const EH_GDI_DCOBJ *seen;
    EH_GDI direct;
    HDC shown=0,mem=0,recreated=0,old_handle=0;
    WORD old_obj=0;
    int save;
    if(!inventory("GDI_BEFORE",&before))return;
    seen=candidate(&before,first);
    check("GDI_USER_DC_BOUND",seen && !(seen->flags&1));
    shown=CreateDC("DISPLAY",0,0,0);
    mem=CreateCompatibleDC(first);
    check("GDI_OWNED_FIXTURES",shown && mem && shown!=mem && shown!=first);
    if(!shown || !mem)goto cleanup;
    if(!inventory("GDI_DURING",&during))goto cleanup;
    seen=candidate(&during,shown);
    check("GDI_DIRECT_DISPLAY_ADDED",seen && !(seen->flags&1) && !candidate(&before,shown) &&
        eh_gdi_sample(shown,640,256,&direct)==EH_LAYOUT_MATCH &&
        direct.object==seen->object);
    check("GDI_DIRECT_STILL_NOT_IN_USER",eh_user_dces(&user) && !has_dc(&user,shown));
    if(seen)old_obj=seen->object;
    seen=candidate(&during,mem);
    check("GDI_MEMORY_DISTINCT",seen && (seen->flags&1) && !candidate(&before,mem));
    old_handle=shown;
    if(DeleteDC(shown)){shown=0;check("GDI_DELETE_DIRECT",1);}
    else{check("GDI_DELETE_DIRECT",0);goto cleanup;}
    if(!inventory("GDI_AFTER_DELETE",&after))goto cleanup;
    check("GDI_DELETED_HANDLE_GONE",!candidate(&after,old_handle) && candidate(&after,mem));
    recreated=CreateDC("DISPLAY",0,0,0);
    check("GDI_RECREATE_DIRECT",recreated!=0);
    if(recreated && inventory("GDI_AFTER_RECREATE",&after)){
        char buf[100];
        int n;
        seen=candidate(&after,recreated);
        check("GDI_RECREATED_HANDLE_PRESENT",seen && !(seen->flags&1) && !candidate(&before,recreated));
        if(seen){
            n=wsprintf(buf,"OBS RECREATE reused_handle=%u reused_object=%u\r\n",
                       recreated==old_handle,seen->object==old_obj);
            if(_lwrite(lf,buf,(UINT)n)!=(UINT)n)good=0;
        }
    }
cleanup:
    if(shown)check("GDI_DIRECT_CLEANUP",DeleteDC(shown)!=0);
    if(recreated)check("GDI_RECREATED_CLEANUP",DeleteDC(recreated)!=0);
    if(mem)check("GDI_MEMORY_CLEANUP",DeleteDC(mem)!=0);
    if(inventory("GDI_AFTER_CLEANUP",&after))check("GDI_EXACT_CANDIDATES_RETURN",inventory_same(&before,&after));
    save=SaveDC(first);
    check("GDI_OWN_SAVE",save!=0);
    if(save){
        if(inventory("GDI_WITH_SAVE",&after)){
            EH_CONTEXT x;
            const EH_GDI_DCOBJ *dc;
            int read_link=eh_dc_context(first,640,256,&x) && (x.flags&EH_CTX_SAVE_DC) && x.saved;
            dc=read_link ? candidate(&after,(HDC)x.saved) : 0;
            /* Compare only the value of the one directly observed link to an
             * already-validated allocator record. Never traverse the chain. */
            check("GDI_SAVED_LOOKALIKE_MATCHES_LINK",dc && after.count==before.count+1 &&
                  inventory_subset(&before,&after) && !candidate(&before,(HDC)x.saved));
        }
        check("GDI_OWN_RESTORE",RestoreDC(first,save)!=0);
    }
    if(inventory("GDI_POST_RESTORE",&after))check("GDI_POST_RESTORE_SAME",inventory_same(&before,&after));
}

static int coverage(char *stage,const HDC *held,unsigned n,EH_COVERAGE *o)
{
    char line[156];
    int got=eh_display_coverage(first,held,n,o);
    if(got!=EH_CLOSURE_UNPROVED){
        int l=wsprintf(line,"OBS OWN %s all=%u listed=%u unknown=%u mem=%u user=%u active=%u outside=%u nonmem_outside=%u\r\n",
            (LPSTR)stage,o->candidates,o->listed,o->unknown,o->unknown_memory,
            o->unknown_with_user,o->unknown_active_user,o->unknown_outside_user,o->unknown_nonmem_outside);
        if(_lwrite(lf,line,(UINT)l)!=(UINT)l)good=0;
    }
    return got;
}

static void ownership_fixture(void)
{
    EH_COVERAGE start,next;
    HDC dc[2];
    int level;
    dc[0]=first;
    if(!first){check("OWN_ANCHOR_HELD",0);return;}
    dc[1]=first;
    check("OWN_DUPLICATE_REFUSED",eh_display_coverage(first,dc,2,&next)==EH_CLOSURE_UNPROVED);
    if(coverage("base",dc,1,&start)!=EH_CLOSURE_UNLISTED){
        check("OWN_BASE_REFUSED",0);
        return;
    }
    check("OWN_BASE_REFUSED",start.listed==1 && start.unknown>0);
    check("OWN_NONCACHE_BLOCKER",start.unknown_outside_user>0 &&
          start.unknown==start.unknown_with_user+start.unknown_outside_user);
    dc[1]=CreateDC("DISPLAY",0,0,0);
    check("OWN_CREATED_DIRECT",dc[1]!=0);
    if(dc[1]){
        check("OWN_UNLISTED_DIRECT_REFUSED",coverage("direct-omitted",dc,1,&next)==EH_CLOSURE_UNLISTED &&
              next.unknown==start.unknown+1 && next.unknown_outside_user==start.unknown_outside_user+1 &&
              next.unknown_nonmem_outside==start.unknown_nonmem_outside+1);
        check("OWN_LISTING_DIRECT_NOT_ENOUGH",coverage("direct-listed",dc,2,&next)==EH_CLOSURE_UNLISTED &&
              next.listed==2 && next.unknown==start.unknown && next.unknown_outside_user==start.unknown_outside_user &&
              next.unknown_nonmem_outside==start.unknown_nonmem_outside);
        check("OWN_MISSING_ANCHOR_REFUSED",eh_display_coverage(first,dc+1,1,&next)==EH_CLOSURE_UNPROVED);
        check("OWN_DELETE_DIRECT",DeleteDC(dc[1])!=0);
    }
    dc[1]=CreateCompatibleDC(first);
    check("OWN_CREATED_MEMORY",dc[1]!=0);
    if(dc[1]){
        check("OWN_UNLISTED_MEMORY_REFUSED",coverage("memory-omitted",dc,1,&next)==EH_CLOSURE_UNLISTED &&
              next.unknown==start.unknown+1 && next.unknown_memory==start.unknown_memory+1 &&
              next.unknown_nonmem_outside==start.unknown_nonmem_outside);
        check("OWN_DELETE_MEMORY",DeleteDC(dc[1])!=0);
    }
    level=SaveDC(first);
    check("OWN_SAVE",level!=0);
    if(level){
        check("OWN_UNLISTED_SAVE_REFUSED",coverage("save-unlisted",dc,1,&next)==EH_CLOSURE_UNLISTED &&
              next.unknown==start.unknown+1 && next.unknown_outside_user==start.unknown_outside_user+1 &&
              next.unknown_nonmem_outside==start.unknown_nonmem_outside+1);
        check("OWN_RESTORE",RestoreDC(first,level)!=0);
    }
    check("OWN_BASE_RETURN",coverage("restore",dc,1,&next)==EH_CLOSURE_UNLISTED &&
          next.candidates==start.candidates && next.unknown==start.unknown &&
          next.unknown_with_user==start.unknown_with_user && next.unknown_outside_user==start.unknown_outside_user &&
          next.unknown_memory==start.unknown_memory &&
          next.unknown_nonmem_outside==start.unknown_nonmem_outside);
}

/* Caller-owned controls deliberately exercise the two refusal paths:
 * visible endpoints changed while the anchor remains held, or the owner's
 * serial changed even if Windows reuses a numeric handle. No stale object
 * is ever passed to GDI, and success is only an observation. */
static void recheck_fixture(void)
{
    EH_WITNESS witness;
    HDC direct=0,recreated=0;
    int save;
    DWORD serial=1;
    check("RECHECK_PREPARE",eh_prepare_witness(first,serial,&witness)==EH_CHECK_READY);
    check("RECHECK_STABLE",eh_check_witness(first,serial,&witness)==EH_CHECK_READY);
    check("RECHECK_STABLE_CONSUMED",eh_check_witness(first,serial,&witness)==EH_CHECK_UNPROVED);

    check("RECHECK_PREPARE_CREATE",eh_prepare_witness(first,serial,&witness)==EH_CHECK_READY);
    direct=CreateDC("DISPLAY",0,0,0);
    check("RECHECK_CREATE",direct!=0);
    if(direct){
        check("RECHECK_CREATE_REFUSED",eh_check_witness(first,serial,&witness)==EH_CHECK_CANDIDATES_CHANGED);
        ++serial;
        check("RECHECK_PREPARE_DELETE",eh_prepare_witness(first,serial,&witness)==EH_CHECK_READY);
        if(DeleteDC(direct)){
            direct=0;
            check("RECHECK_DELETE_REFUSED",eh_check_witness(first,serial,&witness)==EH_CHECK_CANDIDATES_CHANGED);
        }else check("RECHECK_DELETE_REFUSED",0);
    }
    ++serial;
    check("RECHECK_PREPARE_SAVE",eh_prepare_witness(first,serial,&witness)==EH_CHECK_READY);
    save=SaveDC(first);
    check("RECHECK_SAVE",save!=0);
    if(save){
        check("RECHECK_SAVE_REFUSED",eh_check_witness(first,serial,&witness)==EH_CHECK_CONTEXT_CHANGED);
        check("RECHECK_PREPARE_ON_SAVE_REFUSED",
              eh_prepare_witness(first,serial,&witness)==EH_CHECK_CONTEXT_CHANGED && !witness.serial);
        check("RECHECK_RESTORE",RestoreDC(first,save)!=0);
        check("RECHECK_SAVE_REFUSAL_CONSUMED",
              eh_check_witness(first,serial,&witness)==EH_CHECK_UNPROVED);
    }

    ++serial;
    if(!direct)direct=CreateDC("DISPLAY",0,0,0);
    check("RECHECK_OWNED",direct!=0);
    if(direct){
        HDC old=direct;
        EH_GDI former,again;
        int known=eh_gdi_sample(direct,640,256,&former)==EH_LAYOUT_MATCH;
        check("RECHECK_PREPARE_REUSE",eh_prepare_witness(first,serial,&witness)==EH_CHECK_READY);
        ++serial; /* invalidate before mutation; never bless a recycled tuple */
        if(DeleteDC(direct)){
            direct=0;
            recreated=CreateDC("DISPLAY",0,0,0);
            check("RECHECK_OBSERVED_REUSE",recreated && recreated==old && known &&
                  eh_gdi_sample(recreated,640,256,&again)==EH_LAYOUT_MATCH &&
                  again.object==former.object && again.table==former.table);
            check("RECHECK_REUSE_REFUSED",eh_check_witness(first,serial,&witness)==EH_CHECK_OWNER_CHANGED);
            check("RECHECK_REUSE_CONSUMED",eh_check_witness(first,serial,&witness)==EH_CHECK_UNPROVED);
        }else check("RECHECK_REUSE_REFUSED",0);
        if(recreated)check("RECHECK_RECREATED_CLEANUP",DeleteDC(recreated)!=0);
    }
    if(direct)check("RECHECK_DIRECT_CLEANUP",DeleteDC(direct)!=0);
    ++serial;
    check("RECHECK_FINAL_PREPARE",eh_prepare_witness(first,serial,&witness)==EH_CHECK_READY);
    check("RECHECK_FINAL_STABLE",eh_check_witness(first,serial,&witness)==EH_CHECK_READY);
}

/* A verified held handle and an owned direct handle are safe independent
 * observations even if the stock heap census has no trustworthy extent.
 * Never pass a deleted HDC to GDI or dereference its old object. */
static void known_display_lifetime(void)
{
    HDC old,new_h,base_handle;
    EH_GDI before,separate,after,held_after;
    EH_CENSUS user;
    char line[130];
    int n,qualified;
    base_handle=first;
    if(!base_handle)return;
    old=CreateDC("DISPLAY",0,0,0);
    check("GDI_OWNED_EXPLICIT",old && old!=base_handle);
    if(!old)return;
    qualified=eh_gdi_sample(base_handle,640,256,&before)==EH_LAYOUT_MATCH &&
        eh_gdi_sample(old,640,256,&separate)==EH_LAYOUT_MATCH &&
        before.object!=separate.object && before.table==separate.table;
    check("GDI_TWO_KNOWN_DISTINCT",qualified);
    check("GDI_OWNED_NOT_USER",eh_user_dces(&user) && !has_dc(&user,old));
    if(!DeleteDC(old)){check("GDI_OWNED_CLOSE",0);return;}
    check("GDI_OWNED_CLOSE",1);
    new_h=CreateDC("DISPLAY",0,0,0);
    check("GDI_OWNED_RECREATE",new_h && new_h!=base_handle);
    if(!new_h)return;
    if(qualified && eh_gdi_sample(new_h,640,256,&after)==EH_LAYOUT_MATCH &&
       eh_gdi_sample(base_handle,640,256,&held_after)==EH_LAYOUT_MATCH){
        n=wsprintf(line,"OBS PERHANDLE_RECREATE reuse_handle=%u reuse_object=%u same_caps=%u\r\n",
            old==new_h,separate.object==after.object,separate.table==after.table);
        if(_lwrite(lf,line,(UINT)n)!=(UINT)n)good=0;
        check("GDI_HELD_STABLE_AFTER_RECREATE",before.object==held_after.object &&
               before.table==held_after.table && after.object!=held_after.object &&
               after.table==held_after.table);
    }else check("GDI_HELD_STABLE_AFTER_RECREATE",0);
    check("GDI_DELETE_ACTIVE_RECREATION",DeleteDC(new_h)!=0);
}
#endif
static int shift(HDC d,int x,int y)
{
    int q[2],r[6];
    q[0]=x;q[1]=y;
    return Escape(d,0x5860,4,(LPSTR)q,(LPSTR)r)>0 &&
        r[0]==x && r[1]==y && r[2]==320 && r[3]==200 && r[4]==640 && r[5]==256;
}
static int observed(int x,int y)
{
    EH_VIEW v;
    return eh_observe(&v) && v.w==640 && v.h==256 && v.x==x && v.y==y;
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR arg,int show)
{
    HDC dc;
    HCURSOR before;
    (void)arg;
    if(old)return 1;
    lf=_lcreat("C:\\EHOBS.LOG",0);
    if(lf==HFILE_ERROR)return 2;
    check("REAL_WIN3",LOWORD(GetVersion())==3 && !(GetWinFlags()&WF_PMODE));
    check("TANDY_BIOS9",*(const BYTE FAR *)0x00400049UL==9);
#ifdef EH_TEST_LAYOUT
    if(GetPrivateProfileInt("Fixture","OwnShell",0,"C:\\OWNED.INI")==1){
        first=GetDC(0);
        check("OWN_SHELL_LANE",first!=0 && !GetModuleHandle("PROGMAN"));
        ownership_fixture();
        check("OWN_HELD_RELEASE",first && ReleaseDC(0,first)!=0);
        check("PASS",good);
        _lclose(lf);
        ExitWindows(0,0);
        return 0;
    }
#endif
    before=SetCursor(0);
    ShowCursor(FALSE);
    dc=GetDC(0);
    check("SCREEN_DC",dc!=0);
    if(dc) {
        check("PAINT_TOP",PatBlt(dc,0,0,32,8,WHITENESS));
        check("PAINT_FIRST",PatBlt(dc,320,56,32,8,WHITENESS));
        check("PAINT_BAND_SEAM",PatBlt(dc,320,198,16,4,WHITENESS));
        check("PAINT_LAST",PatBlt(dc,632,248,8,8,WHITENESS));
#ifdef EH_TEST_LAYOUT
        check("PAINT_SEAM_DISTINCT",PatBlt(dc,320,199,16,1,BLACKNESS));
#endif
        check("RELEASE_PATTERN_DC",ReleaseDC(0,dc)!=0);
        check("STANDALONE_HOME",EHStandalone(h,old,"",show)==0);
        check("OBS_HOME",observed(0,0));
#ifdef EH_TEST_LAYOUT
        first=GetDC(0);
        check("PRIVATE_HOME",cache(1));
        check("BACKING_HOME",backsample(1));
#endif
        dc=GetDC(0);
        if(!dc)check("PAN_AND_RELEASE",0);
        else {
            int p=shift(dc,320,56);
            check("PAN_CORNER",p);
            check("RELEASE_PAN_DC",ReleaseDC(0,dc)!=0);
            check("OBS_CORNER",observed(320,56));
#ifdef EH_TEST_LAYOUT
            check("PRIVATE_CORNER",cache(0));
            check("BACKING_CORNER",backsample(0));
#endif
        }
        dc=GetDC(0);
        if(!dc)check("RETURN_AND_RELEASE",0);
        else {
            int p=shift(dc,0,0);
            check("PAN_RETURN",p);
            check("RELEASE_RETURN_DC",ReleaseDC(0,dc)!=0);
            check("OBS_RETURN",observed(0,0));
        }
    }
#ifdef EH_TEST_LAYOUT
    check("PRIVATE_RETURN",cache(0));
    check("BACKING_RETURN",backsample(0));
    census();
    gdi_inventory_fixture();
    known_display_lifetime();
    recheck_fixture();
    check("OWN_PROGMAN_LANE",GetModuleHandle("PROGMAN")!=0);
    ownership_fixture();
    contexts();
    check("AFTER_CONTEXTS",cache(0));
    check("HELD_RELEASE",first && ReleaseDC(0,first)!=0);
#endif
    SetCursor(before);
    ShowCursor(TRUE);
    check("PASS",good);
    _lclose(lf);
    ExitWindows(0,0);
    return 0;
}

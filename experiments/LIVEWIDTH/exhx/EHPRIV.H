#ifndef EH_PRIV_H
#define EH_PRIV_H
/* UNPROVED: refuse, leave record untouched. WRONG_SIZE: recorder proved
 * raw/public agreement but the caller's dimension claim is false. */
enum { EH_LAYOUT_UNPROVED,EH_LAYOUT_MATCH,EH_LAYOUT_WRONG_SIZE };
typedef struct {
    WORD dc,segment,object,table,code_bytes,w,h,mm_w,mm_h,planes,bits;
} EH_GDI;
typedef struct {
    WORD segment,code_bytes,region,w,h,full_w,full_h,max_w,max_h,track_w,track_h;
} EH_USER;
int eh_gdi_sample(HDC,int,int,EH_GDI *);
int eh_user_sample(int,int,EH_USER *);

enum { EH_CTX_APP=1,EH_CTX_SAVE_DC=2,EH_CTX_RAW=4,EH_CTX_SAVE_VIS=8 };
typedef struct {
    WORD object,level,saved,app,vis,saved_vis,flags;
    int vis_shape,clip_shape,app_shape;
    RECT visible,effective,application;
} EH_CONTEXT;
/* A successful observation can still have contexts the transaction cannot
 * preserve. It is never an authorization to write. */
int eh_dc_context(HDC,int,int,EH_CONTEXT *);


#define EH_DCE_SLOTS 5
typedef struct {
    WORD hdc,target,paired;
    BYTE flags,refs;
} EH_DCE;
typedef struct {
    EH_DCE slots[EH_DCE_SLOTS];
    unsigned active,screen;
} EH_CENSUS;
typedef struct {
    WORD module,entry_seg,main_seg,tail_seg,main_handle,tail_handle;
    DWORD main_bytes,tail_bytes;
} EH_BACKING;
int eh_user_dces(EH_CENSUS *);
extern WORD eh_back_stage,eh_back_code_size;
extern DWORD eh_back_data_a,eh_back_data_b;
int eh_hpxy_backing(EH_BACKING *);


#define EH_GDI_CAPACITY 24
typedef struct {
    WORD handle,object,bytes,flags;
} EH_GDI_DCOBJ;
typedef struct {
    WORD tables,slots,allocated,count,target_caps,allocator_flags;
    EH_GDI_DCOBJ items[EH_GDI_CAPACITY];
} EH_GDI_INVENTORY;
/* Evidence only. A valid snapshot is not proof of transaction ownership. */
int eh_gdi_inventory(HDC,EH_GDI_INVENTORY *);
extern WORD eh_inventory_stage,eh_alloc_len,eh_alloc_handle,eh_alloc_seg,eh_init_len,eh_init_handle;
extern DWORD eh_alloc_mapped,eh_alloc_bound,eh_init_mapped,eh_init_bound;

/* A caller owns the uninterrupted anchor and invalidates its nonzero
 * serial before its own context/lifetime-changing operations. Matching
 * witnesses are just endpoint equality, NEVER ownership or write permission.
 * A changed or unproved observation is not retryable with the same ticket. */
enum { EH_CHECK_UNPROVED,EH_CHECK_READY,EH_CHECK_OWNER_CHANGED,
       EH_CHECK_CONTEXT_CHANGED,EH_CHECK_CANDIDATES_CHANGED };
typedef struct {
    HDC anchor;
    DWORD serial;
    EH_CONTEXT ctx;
    EH_GDI_INVENTORY candidates;
} EH_WITNESS;
int eh_prepare_witness(HDC,DWORD,EH_WITNESS *);
int eh_check_witness(HDC,DWORD,EH_WITNESS *);

/* These counts describe only validated, same-caps type-7 candidates.
 * They do not infer ownership from USER cache membership or lack of it. */
enum { EH_CLOSURE_UNPROVED, EH_CLOSURE_UNLISTED, EH_CLOSURE_ALL_LISTED };
typedef struct {
    unsigned candidates,listed,unknown,unknown_memory,unknown_with_user,
        unknown_active_user,unknown_outside_user,unknown_nonmem_outside;
} EH_COVERAGE;
int eh_display_coverage(HDC,const HDC *,unsigned,EH_COVERAGE *);

#endif

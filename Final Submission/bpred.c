#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

#include "host.h"
#include "misc.h"
#include "machine.h"
#include "bpred.h"

/* turn this on to enable the SimpleScalar 2.0 RAS bug */
/* #define RAS_BUG_COMPATIBLE */

/* create a branch predictor */
struct bpred_t *			/* branch predictory instance */
bpred_create(enum bpred_class class,	/* type of predictor to create */
	     unsigned int bimod_size,	/* bimod table size */
	     unsigned int l1size,	/* 2lev l1 table size */
	     unsigned int l2size,	/* 2lev l2 table size */
	     unsigned int meta_size,	/* meta table size */
	     unsigned int shift_width,	/* history register width */
	     unsigned int xor,  	/* history xor address flag */
	     unsigned int btb_sets,	/* number of sets in BTB */ 
	     unsigned int btb_assoc,	/* BTB associativity */
	     unsigned int retstack_size) /* num entries in ret-addr stack */
{
  struct bpred_t *pred;
if (!btb_sets || (btb_sets & (btb_sets - 1)) != 0) {
        fatal("number of BTB sets must be non-zero and a power of two");
    }
  if (!(pred = calloc(1, sizeof(struct bpred_t))))
    fatal("out of virtual memory");

  pred->class = class;

  switch (class) {
  case BPredComb:
    /* bimodal component */
    pred->dirpred.bimod = 
      bpred_dir_create(BPred2bit, bimod_size, 0, 0, 0);

    /* 2-level component */
    pred->dirpred.twolev = 
      bpred_dir_create(BPred2Level, l1size, l2size, shift_width, xor);

    /* metapredictor component */
    pred->dirpred.meta = 
      bpred_dir_create(BPred2bit, meta_size, 0, 0, 0);

    break;

  case BPred2Level:
    pred->dirpred.twolev = 
      bpred_dir_create(class, l1size, l2size, shift_width, xor);

    break;

  case BPred2bit:
    pred->dirpred.bimod = 
      bpred_dir_create(class, bimod_size, 0, 0, 0);
break;
case BPredNew2bit:
{
    if (bimod_size != 0)
    {
        if (!(pred->dirpred.new2bit = 
            bpred_dir_create_new2bit(bimod_size)))
            return NULL;
    }
    break;
};


  case BPredTaken:
  case BPredNotTaken:
    /* no other state */
    break;

  default:
    panic("bogus predictor class");
  }

  /* allocate ret-addr stack */
  switch (class) {
  case BPredComb:
  case BPred2Level:
  case BPred2bit:
    {
      int i;

      /* allocate BTB */
      if (!btb_sets || (btb_sets & (btb_sets-1)) != 0)
	fatal("number of BTB sets must be non-zero and a power of two");
      if (!btb_assoc || (btb_assoc & (btb_assoc-1)) != 0)
	fatal("BTB associativity must be non-zero and a power of two");

      if (!(pred->btb.btb_data = calloc(btb_sets * btb_assoc,
					sizeof(struct bpred_btb_ent_t))))
	fatal("cannot allocate BTB");

      pred->btb.sets = btb_sets;
      pred->btb.assoc = btb_assoc;

      if (pred->btb.assoc > 1)
	for (i=0; i < (pred->btb.assoc*pred->btb.sets); i++)
	  {
	    if (i % pred->btb.assoc != pred->btb.assoc - 1)
	      pred->btb.btb_data[i].next = &pred->btb.btb_data[i+1];
	    else
	      pred->btb.btb_data[i].next = NULL;
	    
	    if (i % pred->btb.assoc != pred->btb.assoc - 1)
	      pred->btb.btb_data[i+1].prev = &pred->btb.btb_data[i];
	  }

      /* allocate retstack */
      if ((retstack_size & (retstack_size-1)) != 0)
	fatal("Return-address-stack size must be zero or a power of two");
      
      pred->retstack.size = retstack_size;
      if (retstack_size)
	if (!(pred->retstack.stack = calloc(retstack_size, 
					    sizeof(struct bpred_btb_ent_t))))
	  fatal("cannot allocate return-address-stack");
      pred->retstack.tos = retstack_size - 1;
      
      break;
    }
    
  case BPredNew2bit: // Add the new case here
    {
      int i;

      /* allocate BTB */
      if (!btb_sets || (btb_sets & (btb_sets - 1)) != 0)
        fatal("number of BTB sets must be non-zero and a power of two");
      if (!btb_assoc || (btb_assoc & (btb_assoc - 1)) != 0)
        fatal("BTB associativity must be non-zero and a power of two");

      if (!(pred->btb.btb_data = calloc(btb_sets * btb_assoc,
                                        sizeof(struct bpred_btb_ent_t))))
        fatal("cannot allocate BTB");

      pred->btb.sets = btb_sets;
      pred->btb.assoc = btb_assoc;

      if (pred->btb.assoc > 1)
        for (i = 0; i < (pred->btb.assoc * pred->btb.sets); i++) {
          if (i % pred->btb.assoc != pred->btb.assoc - 1)
            pred->btb.btb_data[i].next = &pred->btb.btb_data[i + 1];
          else
            pred->btb.btb_data[i].next = NULL;

          if (i % pred->btb.assoc != pred->btb.assoc - 1)
            pred->btb.btb_data[i + 1].prev = &pred->btb.btb_data[i];
        }

      /* allocate retstack */
      if ((retstack_size & (retstack_size - 1)) != 0)
        fatal("Return-address-stack size must be zero or a power of two");

      pred->retstack.size = retstack_size;
      if (retstack_size)
        if (!(pred->retstack.stack = calloc(retstack_size,
                                            sizeof(struct bpred_btb_ent_t))))
          fatal("cannot allocate return-address-stack");
      pred->retstack.tos = retstack_size - 1;

      break;
    }
  
  case BPredTaken:
  case BPredNotTaken:
    /* no other state */
    break;

  default:
    panic("bogus predictor class");
  }

  return pred;
}

/* create a branch direction predictor */
struct bpred_dir_t *		/* branch direction predictor instance */
bpred_dir_create (
  enum bpred_class class,	/* type of predictor to create */
  unsigned int l1size,	 	/* level-1 table size */
  unsigned int l2size,	 	/* level-2 table size (if relevant) */
  unsigned int shift_width,	/* history register width */
  unsigned int xor)            /* history xor address flag */
{
  struct bpred_dir_t *pred_dir;
  int flipflop;
  

  pred_dir = (struct bpred_dir_t *)calloc(1, sizeof(struct bpred_dir_t));
  if (!pred_dir)
    fatal("out of virtual memory");

  pred_dir->class = class;

  switch (class) {
    case BPredNew2bit:
    {
      if (!l1size || (l1size & (l1size-1)) != 0)
        fatal("2-bit predictor size must be non-zero and power of two");
      
      pred_dir->class = BPredNew2bit;
      pred_dir->config.new_2bit.size = l1size;
      pred_dir->config.new_2bit.table = 
          (unsigned char *)calloc(l1size, sizeof(unsigned char));
      
      if (!pred_dir->config.new_2bit.table)
        fatal("out of virtual memory");

      // Initialize to weakly taken
      for (int i = 0; i < l1size; i++)
        pred_dir->config.new_2bit.table[i] = WK_TAKEN;
        
      return pred_dir;
    }
  case BPred2Level:
    {
      if (!l1size || (l1size & (l1size-1)) != 0)
	fatal("level-1 size, `%d', must be non-zero and a power of two", 
	      l1size);
      pred_dir->config.two.l1size = l1size;
      
      if (!l2size || (l2size & (l2size-1)) != 0)
	fatal("level-2 size, `%d', must be non-zero and a power of two", 
	      l2size);
      pred_dir->config.two.l2size = l2size;
      
      if (!shift_width || shift_width > 30)
	fatal("shift register width, `%d', must be non-zero and positive",
	      shift_width);
      pred_dir->config.two.shift_width = shift_width;
      
      pred_dir->config.two.xor = xor;
      pred_dir->config.two.shiftregs = calloc(l1size, sizeof(int));
      if (!pred_dir->config.two.shiftregs)
	fatal("cannot allocate shift register table");
      
      pred_dir->config.two.l2table = calloc(l2size, sizeof(unsigned char));
      if (!pred_dir->config.two.l2table)
	fatal("cannot allocate second level table");

      /* initialize counters to weakly this-or-that */
      flipflop = 1;
      int cnt;
      for (cnt = 0; cnt < l2size; cnt++)
	{
	  pred_dir->config.two.l2table[cnt] = flipflop;
	  flipflop = 3 - flipflop;
	}

      break;
    }

  case BPred2bit:
    if (!l1size || (l1size & (l1size-1)) != 0)
      fatal("2bit table size, `%d', must be non-zero and a power of two", 
	    l1size);
    pred_dir->config.bimod.size = l1size;
    if (!(pred_dir->config.bimod.table =
	  calloc(l1size, sizeof(unsigned char))))
      fatal("cannot allocate 2bit storage");
    /* initialize counters to weakly this-or-that */
    flipflop = 1;
    int cnt;
    for (cnt = 0; cnt < l1size; cnt++)
      {
	pred_dir->config.bimod.table[cnt] = flipflop;
	flipflop = 3 - flipflop;
      }

    break;

  case BPredTaken:
  case BPredNotTaken:
    /* no other state */
    break;

  default:
    panic("bogus branch direction predictor class");
  }

  return pred_dir;
}

struct bpred_dir_t *
bpred_dir_create_new2bit(unsigned int size)
{
    struct bpred_dir_t *pred_dir;

    if (!size || (size & (size - 1)) != 0) {
        fatal("2-bit predictor size must be non-zero and power of two");
    }

    pred_dir = (struct bpred_dir_t *)calloc(1, sizeof(struct bpred_dir_t));
    if (!pred_dir) {
        fatal("out of virtual memory");
    }

    pred_dir->class = BPredNew2bit;
    pred_dir->config.new_2bit.size = size;
    pred_dir->config.new_2bit.table = (unsigned char *)calloc(size, sizeof(unsigned char));
    if (!pred_dir->config.new_2bit.table) {
        fatal("out of virtual memory");
    }

    // Initialize to weakly taken
    for (int i = 0; i < size; i++) {
        pred_dir->config.new_2bit.table[i] = WK_TAKEN;
    }

    return pred_dir;
}

/* print branch direction predictor configuration */
void
bpred_dir_config(
  struct bpred_dir_t *pred_dir,	/* branch direction predictor instance */
  char name[],			/* predictor name */
  FILE *stream)			/* output stream */
{
  switch (pred_dir->class) {

  case BPredNew2bit:
    fprintf(stream, "pred_dir: %s: new-2bit: %d entries, direct-mapped\n",
        name, pred_dir->config.new_2bit.size);
    break;
  
  case BPred2Level:
    fprintf(stream,
      "pred_dir: %s: 2-lvl: %d l1-sz, %d bits/ent, %s xor, %d l2-sz, direct-mapped\n",
      name, pred_dir->config.two.l1size, pred_dir->config.two.shift_width,
      pred_dir->config.two.xor ? "" : "no", pred_dir->config.two.l2size);
    break;

  case BPred2bit:
    fprintf(stream, "pred_dir: %s: 2-bit: %d entries, direct-mapped\n",
      name, pred_dir->config.bimod.size);
    break;

  case BPredTaken:
    fprintf(stream, "pred_dir: %s: predict taken\n", name);
    break;

  case BPredNotTaken:
    fprintf(stream, "pred_dir: %s: predict not taken\n", name);
    break;

  default:
    panic("bogus branch direction predictor class");
  }
}

/* print branch predictor configuration */


/* print predictor stats */
void
bpred_stats(struct bpred_t *pred,	/* branch predictor instance */
	    FILE *stream)		/* output stream */
{
  fprintf(stream, "pred: addr-prediction rate = %f\n",
	  (double)pred->addr_hits/(double)(pred->addr_hits+pred->misses));
  fprintf(stream, "pred: dir-prediction rate = %f\n",
	  (double)pred->dir_hits/(double)(pred->dir_hits+pred->misses));
}





#define BIMOD_HASH(PRED, ADDR) \
  ((((ADDR) >> 19) ^ ((ADDR) >> MD_BR_SHIFT)) & ((PRED)->config.bimod.size-1))

/* predicts a branch direction */
char *                        /* pointer to counter */
bpred_dir_lookup(struct bpred_dir_t *pred_dir, /* branch dir predictor inst */
                 md_addr_t baddr)              /* branch address */
{
    unsigned char *p = NULL;

    /* Except for jumps, get a pointer to direction-prediction bits */
    switch (pred_dir->class) {
        case BPredNew2bit: {
            int index = (baddr >> 2) & (pred_dir->config.new_2bit.size - 1);
            return &pred_dir->config.new_2bit.table[index];
        }
        case BPred2Level: {
            int l1index, l2index;

            /* traverse 2-level tables */
            l1index = (baddr >> MD_BR_SHIFT) & (pred_dir->config.two.l1size - 1);
            l2index = pred_dir->config.two.shiftregs[l1index];
            if (pred_dir->config.two.xor) {
                l2index = (((l2index ^ (baddr >> MD_BR_SHIFT))
                            & ((1 << pred_dir->config.two.shift_width) - 1))
                           | ((baddr >> MD_BR_SHIFT)
                              << pred_dir->config.two.shift_width));
            } else {
                l2index = l2index
                          | ((baddr >> MD_BR_SHIFT) << pred_dir->config.two.shift_width);
            }
            l2index = l2index & (pred_dir->config.two.l2size - 1);

            /* get a pointer to prediction state information */
            p = &pred_dir->config.two.l2table[l2index];
            break;
        }
        case BPred2bit: {
            p = &pred_dir->config.bimod.table[BIMOD_HASH(pred_dir, baddr)];
            break;
        }
        case BPredTaken:
        case BPredNotTaken: {
            break;
        }
        default: {
            panic("bogus branch direction predictor class");
        }
    }

    return (char *)p;
}

/* probe a predictor for a next fetch address, the predictor is probed
   with branch address BADDR, the branch target is BTARGET (used for
   static predictors), and OP is the instruction opcode (used to simulate
   predecode bits; a pointer to the predictor state entry (or null for jumps)
   is returned in *DIR_UPDATE_PTR (used for updating predictor state),
   and the non-speculative top-of-stack is returned in stack_recover_idx 
   (used for recovering ret-addr stack after mis-predict).  */
md_addr_t				/* predicted branch target addr */
bpred_lookup(struct bpred_t *pred,	/* branch predictor instance */
	     md_addr_t baddr,		/* branch address */
	     md_addr_t btarget,		/* branch target if taken */
	     enum md_opcode op,		/* opcode of instruction */
	     int is_call,		/* non-zero if inst is fn call */
	     int is_return,		/* non-zero if inst is fn return */
	     struct bpred_update_t *dir_update_ptr, /* pred state pointer */
	     int *stack_recover_idx)	/* Non-speculative top-of-stack;
					 * used on mispredict recovery */
{
  struct bpred_btb_ent_t *pbtb = NULL;
  
  int i;

  if (!dir_update_ptr)
    panic("no bpred update record");

  /* if this is not a branch, return not-taken */
  if (!(MD_OP_FLAGS(op) & F_CTRL))
    return 0;

  pred->lookups++;

  dir_update_ptr->dir.ras = FALSE;
  dir_update_ptr->pdir1 = NULL;
  dir_update_ptr->pdir2 = NULL;
  dir_update_ptr->pmeta = NULL;
  /* Except for jumps, get a pointer to direction-prediction bits */
  switch (pred->class) {
    case BPredComb:
      if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) != (F_CTRL|F_UNCOND))
	{
	  char *bimod, *twolev, *meta;
	  bimod = bpred_dir_lookup (pred->dirpred.bimod, baddr);
	  twolev = bpred_dir_lookup (pred->dirpred.twolev, baddr);
	  meta = bpred_dir_lookup (pred->dirpred.meta, baddr);
	  dir_update_ptr->pmeta = meta;
	  dir_update_ptr->dir.meta  = (*meta >= 2);
	  dir_update_ptr->dir.bimod = (*bimod >= 2);
	  dir_update_ptr->dir.twolev  = (*twolev >= 2);
	  if (*meta >= 2)
	    {
	      dir_update_ptr->pdir1 = twolev;
	      dir_update_ptr->pdir2 = bimod;
	    }
	  else
	    {
	      dir_update_ptr->pdir1 = bimod;
	      dir_update_ptr->pdir2 = twolev;
	    }
	}
      break;
    case BPred2Level:
      if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) != (F_CTRL|F_UNCOND))
	{
	  dir_update_ptr->pdir1 =
	    bpred_dir_lookup (pred->dirpred.twolev, baddr);
	}
      break;
    case BPred2bit:
      if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) != (F_CTRL|F_UNCOND))
	{
	  dir_update_ptr->pdir1 =
	    bpred_dir_lookup (pred->dirpred.bimod, baddr);
	}
      break;
  case BPredNew2bit:
      if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) != (F_CTRL|F_UNCOND))
        {
          dir_update_ptr->pdir1 = 
            bpred_dir_lookup(pred->dirpred.new2bit, baddr);
        }
      break;
    case BPredTaken:
      return btarget;
    case BPredNotTaken:
      if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) != (F_CTRL|F_UNCOND))
	{
	  return baddr + sizeof(md_inst_t);
	}
      else
	{
	  return btarget;
	}
    default:
      panic("bogus predictor class");
  }

  if (pred->retstack.size)
    *stack_recover_idx = pred->retstack.tos;
  else
    *stack_recover_idx = 0;

  /* if this is a return, pop return-address stack */
  if (is_return && pred->retstack.size)
    {
      md_addr_t target = pred->retstack.stack[pred->retstack.tos].target;
      pred->retstack.tos = (pred->retstack.tos + pred->retstack.size - 1)
	                   % pred->retstack.size;
      pred->retstack_pops++;
      dir_update_ptr->dir.ras = TRUE; /* using RAS here */
      return target;
    }

#ifndef RAS_BUG_COMPATIBLE
  /* if function call, push return-address onto return-address stack */
  if (is_call && pred->retstack.size)
    {
      pred->retstack.tos = (pred->retstack.tos + 1)% pred->retstack.size;
      pred->retstack.stack[pred->retstack.tos].target = 
	baddr + sizeof(md_inst_t);
      pred->retstack_pushes++;
    }
#endif /* !RAS_BUG_COMPATIBLE */
  
  /* not a return. Get a pointer into the BTB */
  int index;
  index = (baddr >> MD_BR_SHIFT) & (pred->btb.sets - 1);

  if (pred->btb.assoc > 1)
    {
      index *= pred->btb.assoc;

      /* Now we know the set; look for a PC match */
      for (i = index; i < (index+pred->btb.assoc) ; i++)
	if (pred->btb.btb_data[i].addr == baddr)
	  {
	    /* match */
	    pbtb = &pred->btb.btb_data[i];
	    break;
	  }
    }	
  else
    {
      pbtb = &pred->btb.btb_data[index];
      if (pbtb->addr != baddr)
	pbtb = NULL;
    }

  /*
   * We now also have a pointer into the BTB for a hit, or NULL otherwise
   */

  /* if this is a jump, ignore predicted direction; we know it's taken. */
  if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) == (F_CTRL|F_UNCOND))
    {
      return (pbtb ? pbtb->target : 1);
    }

  /* otherwise we have a conditional branch */
  if (pbtb == NULL)
    {
      /* BTB miss -- just return a predicted direction */
      return ((*(dir_update_ptr->pdir1) >= 2)
	      ? /* taken */ 1
	      : /* not taken */ 0);
    }
  else
    {
      /* BTB hit, so return target if it's a predicted-taken branch */
      return ((*(dir_update_ptr->pdir1) >= 2)
	      ? /* taken */ pbtb->target
	      : /* not taken */ 0);
    }
}

void
bpred_config(struct bpred_t *pred,	/* branch predictor instance */
	     FILE *stream)		/* output stream */
{
  switch (pred->class) {

  case BPredNew2bit:{
    bpred_dir_config(pred->dirpred.new2bit, "new2bit", stream);
    fprintf(stream, "btb: %d sets x %d associativity", 
        pred->btb.sets, pred->btb.assoc);
    fprintf(stream, "ret_stack: %d entries", pred->retstack.size);
    break;}
  
  case BPredComb:{
    bpred_dir_config (pred->dirpred.bimod, "bimod", stream);
    bpred_dir_config (pred->dirpred.twolev, "2lev", stream);
    bpred_dir_config (pred->dirpred.meta, "meta", stream);
    fprintf(stream, "btb: %d sets x %d associativity", 
	    pred->btb.sets, pred->btb.assoc);
    fprintf(stream, "ret_stack: %d entries", pred->retstack.size);
    break;}

  case BPred2Level:{
    bpred_dir_config (pred->dirpred.twolev, "2lev", stream);
    fprintf(stream, "btb: %d sets x %d associativity", 
	    pred->btb.sets, pred->btb.assoc);
    fprintf(stream, "ret_stack: %d entries", pred->retstack.size);
    break;}

  case BPred2bit:{
    bpred_dir_config (pred->dirpred.bimod, "bimod", stream);
    fprintf(stream, "btb: %d sets x %d associativity", 
	    pred->btb.sets, pred->btb.assoc);
    fprintf(stream, "ret_stack: %d entries", pred->retstack.size);
    break;}

  case BPredTaken:{
    bpred_dir_config (pred->dirpred.bimod, "taken", stream);
    break;}
  case BPredNotTaken:{
    bpred_dir_config (pred->dirpred.bimod, "nottaken", stream);
    break;
  }
  default:{
    panic("bogus branch predictor class");
  }
}}

/* print predictor stats */


/* register branch predictor stats */
void
bpred_reg_stats(struct bpred_t *pred,	/* branch predictor instance */
		struct stat_sdb_t *sdb)	/* stats database */
{
  char buf[512], buf1[512], *name;

  /* get a name for this predictor */
  switch (pred->class)
    {
    case BPredNew2bit:{
    name = "bpred_new2bit";
    sprintf(buf, "%s.lookups", name);
    stat_reg_counter(sdb, buf, "total number of bpred lookups",
                    &pred->lookups, 0, NULL);

    sprintf(buf, "%s.updates", name);
    sprintf(buf1, "%s.dir_hits + %s.misses", name, name);
    stat_reg_formula(sdb, buf, "total number of updates", buf1, "%12.0f");

    sprintf(buf, "%s.addr_hits", name);
    stat_reg_counter(sdb, buf, "total number of address-predicted hits", 
                    &pred->addr_hits, 0, NULL);

    sprintf(buf, "%s.dir_hits", name);
    stat_reg_counter(sdb, buf, 
                    "total number of direction-predicted hits "
                    "(includes addr-hits)", 
                    &pred->dir_hits, 0, NULL);

    sprintf(buf, "%s.misses", name);
    stat_reg_counter(sdb, buf, "total number of misses", 
                    &pred->misses, 0, NULL);

    sprintf(buf, "%s.bpred_addr_rate", name);
    sprintf(buf1, "%s.addr_hits / %s.updates", name, name);
    stat_reg_formula(sdb, buf,
                    "branch address-prediction rate (i.e., addr-hits/updates)",
                    buf1, "%9.4f");

    sprintf(buf, "%s.bpred_dir_rate", name);
    sprintf(buf1, "%s.dir_hits / %s.updates", name, name);
    stat_reg_formula(sdb, buf,
                    "branch direction-prediction rate (i.e., all-hits/updates)",
                    buf1, "%9.4f");
    break;
    }
    case BPredComb:{
      name = "bpred_comb";
      break;}
    case BPred2Level:{
      name = "bpred_2lev";
      break;}
    case BPred2bit:{
      name = "bpred_bimod";
      break;}
    case BPredTaken:{
      name = "bpred_taken";
      break;}
    case BPredNotTaken:{
      name = "bpred_nottaken";
      break;}
    default:{
      panic("bogus branch predictor class");
    }}

  sprintf(buf, "%s.lookups", name);
  stat_reg_counter(sdb, buf, "total number of bpred lookups",
		   &pred->lookups, 0, NULL);
  sprintf(buf, "%s.updates", name);
  sprintf(buf1, "%s.dir_hits + %s.misses", name, name);
  stat_reg_formula(sdb, buf, "total number of updates", buf1, "%12.0f");
  sprintf(buf, "%s.addr_hits", name);
  stat_reg_counter(sdb, buf, "total number of address-predicted hits", 
		   &pred->addr_hits, 0, NULL);
  sprintf(buf, "%s.dir_hits", name);
  stat_reg_counter(sdb, buf, 
		   "total number of direction-predicted hits "
		   "(includes addr-hits)", 
		   &pred->dir_hits, 0, NULL);
  if (pred->class == BPredComb)
    {
      sprintf(buf, "%s.used_bimod", name);
      stat_reg_counter(sdb, buf, 
		       "total number of bimodal predictions used", 
		       &pred->used_bimod, 0, NULL);
      sprintf(buf, "%s.used_2lev", name);
      stat_reg_counter(sdb, buf, 
		       "total number of 2-level predictions used", 
		       &pred->used_2lev, 0, NULL);
    }
  sprintf(buf, "%s.misses", name);
  stat_reg_counter(sdb, buf, "total number of misses", &pred->misses, 0, NULL);
  sprintf(buf, "%s.jr_hits", name);
  stat_reg_counter(sdb, buf,
		   "total number of address-predicted hits for JR's",
		   &pred->jr_hits, 0, NULL);
  sprintf(buf, "%s.jr_seen", name);
  stat_reg_counter(sdb, buf,
		   "total number of JR's seen",
		   &pred->jr_seen, 0, NULL);
  sprintf(buf, "%s.jr_non_ras_hits.PP", name);
  stat_reg_counter(sdb, buf,
		   "total number of address-predicted hits for non-RAS JR's",
		   &pred->jr_non_ras_hits, 0, NULL);
  sprintf(buf, "%s.jr_non_ras_seen.PP", name);
  stat_reg_counter(sdb, buf,
		   "total number of non-RAS JR's seen",
		   &pred->jr_non_ras_seen, 0, NULL);
  sprintf(buf, "%s.bpred_addr_rate", name);
  sprintf(buf1, "%s.addr_hits / %s.updates", name, name);
  stat_reg_formula(sdb, buf,
		   "branch address-prediction rate (i.e., addr-hits/updates)",
		   buf1, "%9.4f");
  sprintf(buf, "%s.bpred_dir_rate", name);
  sprintf(buf1, "%s.dir_hits / %s.updates", name, name);
  stat_reg_formula(sdb, buf,
		  "branch direction-prediction rate (i.e., all-hits/updates)",
		  buf1, "%9.4f");
  sprintf(buf, "%s.bpred_jr_rate", name);
  sprintf(buf1, "%s.jr_hits / %s.jr_seen", name, name);
  stat_reg_formula(sdb, buf,
		  "JR address-prediction rate (i.e., JR addr-hits/JRs seen)",
		  buf1, "%9.4f");
  sprintf(buf, "%s.bpred_jr_non_ras_rate.PP", name);
  sprintf(buf1, "%s.jr_non_ras_hits.PP / %s.jr_non_ras_seen.PP", name, name);
  stat_reg_formula(sdb, buf,
		   "non-RAS JR addr-pred rate (ie, non-RAS JR hits/JRs seen)",
		   buf1, "%9.4f");
  sprintf(buf, "%s.retstack_pushes", name);
  stat_reg_counter(sdb, buf,
		   "total number of address pushed onto ret-addr stack",
		   &pred->retstack_pushes, 0, NULL);
  sprintf(buf, "%s.retstack_pops", name);
  stat_reg_counter(sdb, buf,
		   "total number of address popped off of ret-addr stack",
		   &pred->retstack_pops, 0, NULL);
  sprintf(buf, "%s.used_ras.PP", name);
  stat_reg_counter(sdb, buf,
		   "total number of RAS predictions used",
		   &pred->used_ras, 0, NULL);
  sprintf(buf, "%s.ras_hits.PP", name);
  stat_reg_counter(sdb, buf,
		   "total number of RAS hits",
		   &pred->ras_hits, 0, NULL);
  sprintf(buf, "%s.ras_rate.PP", name);
  sprintf(buf1, "%s.ras_hits.PP / %s.used_ras.PP", name, name);
  stat_reg_formula(sdb, buf,
		   "RAS prediction rate (i.e., RAS hits/used RAS)",
		   buf1, "%9.4f");
}

void
bpred_after_priming(struct bpred_t *bpred)
{
  if (bpred == NULL){}
    return;

  bpred->lookups = 0;
  bpred->addr_hits = 0;
  bpred->dir_hits = 0;
  bpred->used_ras = 0;
  bpred->used_bimod = 0;
  bpred->used_2lev = 0;
  bpred->jr_hits = 0;
  bpred->jr_seen = 0;
  bpred->misses = 0;
  bpred->retstack_pops = 0;
  bpred->retstack_pushes = 0;
  bpred->ras_hits = 0;
}

void
bpred_recover(struct bpred_t *pred,    /* branch predictor instance */
              md_addr_t baddr,         /* branch address */
              int stack_recover_idx)   /* Non-speculative top-of-stack */
{
    if (pred == NULL) {
        return;
    }

    pred->retstack.tos = stack_recover_idx;
}

void
bpred_update(struct bpred_t *pred,    /* branch predictor instance */
             md_addr_t baddr,         /* branch address */
             md_addr_t btarget,       /* resolved branch target */
             int taken,               /* non-zero if branch was taken */
             int pred_taken,          /* non-zero if branch was pred taken */
             int correct,             /* was earlier addr prediction ok? */
             enum md_opcode op,       /* opcode of instruction */
             struct bpred_update_t *dir_update_ptr) /* pred state pointer */
{
    struct bpred_btb_ent_t *pbtb = NULL;
    struct bpred_btb_ent_t *lruhead = NULL, *lruitem = NULL;
    int index, i;

    /* don't update state for non-branch instructions or stateless predictors */
    if (!(MD_OP_FLAGS(op) & F_CTRL)) {
        return;
    }

    /* Have a branch here */
    if (correct) {
        pred->addr_hits++;
    }

    if (!!pred_taken == !!taken) {
        pred->dir_hits++;
    } else {
        pred->misses++;
    }

    /* update RAS stats */
    if (dir_update_ptr->dir.ras) {
        pred->used_ras++;
        if (correct) {
            pred->ras_hits++;
        }
    } else if ((MD_OP_FLAGS(op) & (F_CTRL|F_COND)) == (F_CTRL|F_COND)) {
        if (dir_update_ptr->dir.meta) {
            pred->used_2lev++;
        } else {
            pred->used_bimod++;
        }
    }

    /* update JR stats - don't change state for returns using retstack */
    if (MD_IS_INDIR(op)) {
        pred->jr_seen++;
        if (correct) {
            pred->jr_hits++;
        }
        
        if (!dir_update_ptr->dir.ras) {
            pred->jr_non_ras_seen++;
            if (correct) {
                pred->jr_non_ras_hits++;
            } else {
                /* return that used the ret-addr stack; no further work to do */
                return;
            }
        }
    }

    /* Can exit now if this is a stateless predictor */
    if (pred->class == BPredNotTaken || pred->class == BPredTaken) {
        return;
    }

    /* 
     * Now we know the branch didn't use the ret-addr stack, and that this
     * is a stateful predictor 
     */

#ifdef RAS_BUG_COMPATIBLE
    /* if function call, push return-address onto return-address stack */
    if (MD_IS_CALL(op) && pred->retstack.size) {
        pred->retstack.tos = (pred->retstack.tos + 1) % pred->retstack.size;
        pred->retstack.stack[pred->retstack.tos].target = 
            baddr + sizeof(md_inst_t);
        pred->retstack_pushes++;
    }
#endif /* RAS_BUG_COMPATIBLE */
  
    /* not a return. Get a pointer into the BTB */
    index = (baddr >> MD_BR_SHIFT) & (pred->btb.sets - 1);

    /* handle BTB associativity */
    if (pred->btb.assoc > 1) {
        index *= pred->btb.assoc;

        /* search for matching PC in set */
        for (i = index; i < (index + pred->btb.assoc); i++) {
            if (pred->btb.btb_data[i].addr == baddr) {
                /* found matching entry */
                pbtb = &pred->btb.btb_data[i];
                break;
            }
        }
    } else {
        /* direct-mapped BTB */
        pbtb = &pred->btb.btb_data[index];
        if (pbtb->addr != baddr) {
            pbtb = NULL;
        }
    }

    /*
     * Handle branch prediction based on type
     */

    /* unconditional branches are always taken */
    if ((MD_OP_FLAGS(op) & (F_CTRL|F_UNCOND)) == (F_CTRL|F_UNCOND)) {
        return (pbtb ? pbtb->target : 1);
    }

    /* handle conditional branch BTB miss */
    if (pbtb == NULL) {
        /* BTB miss - return predicted direction */
        return ((*(dir_update_ptr->pdir1) >= 2)
                ? /* taken */ 1
                : /* not taken */ 0);
    } else {
        /* BTB hit - return target if predicted taken */
        return ((*(dir_update_ptr->pdir1) >= 2)
                ? /* taken */ pbtb->target 
                : /* not taken */ 0);
    }
}



#ifndef ElfW
#define ElfW(type) _ElfW(Elf, __WORDSIZE, type)
#define _ElfW(e,w,t) _ElfW_1(e,w,_##t)
#define _ElfW_1(e,w,t) e##w##t
#endif
#ifndef EF_ARM_EABI_VER5
#define EF_ARM_EABI_VER5 0x05000000
#endif
/* Non-ARM/x86 relocation constants referenced by Linux host scripts (glibc elf.h) */
#ifndef R_LARCH_32
#define R_LARCH_32 1
#endif
#ifndef R_LARCH_64
#define R_LARCH_64 2
#endif
#ifndef R_LARCH_MARK_LA
#define R_LARCH_MARK_LA 20
#endif
#ifndef R_LARCH_SOP_PUSH_PLT_PCREL
#define R_LARCH_SOP_PUSH_PLT_PCREL 29
#endif
#ifndef R_PPC_ADDR32
#define R_PPC_ADDR32 1
#endif
#ifndef R_PPC64_ADDR64
#define R_PPC64_ADDR64 38
#endif
#ifndef R_SH_DIR32
#define R_SH_DIR32 1
#endif
#ifndef R_SPARC_64
#define R_SPARC_64 32
#endif
#ifndef R_MIPS_32
#define R_MIPS_32 2
#endif
#ifndef R_MIPS_64
#define R_MIPS_64 18
#endif
#ifndef R_MIPS_HIGHER
#define R_MIPS_HIGHER 28
#endif
#ifndef R_MIPS_HIGHEST
#define R_MIPS_HIGHEST 29
#endif
#ifndef R_390_32
#define R_390_32 4
#endif
#ifndef R_390_64
#define R_390_64 22
#endif
#ifndef R_AARCH64_ABS64
#define R_AARCH64_ABS64 257
#endif
#ifndef EM_LOONGARCH
#define EM_LOONGARCH 258
#endif
#undef ELF32_ST_BIND
#undef ELF32_ST_TYPE
#undef ELF64_ST_BIND
#undef ELF64_ST_TYPE
#undef ELF32_ST_INFO
#undef ELF64_ST_INFO
#define ELF32_ST_BIND(val) (((unsigned char)(val)) >> 4)
#define ELF32_ST_TYPE(val) ((val) & 0xf)
#define ELF32_ST_INFO(bind, type) (((bind) << 4) + ((type) & 0xf))
#define ELF64_ST_BIND(val) ELF32_ST_BIND(val)
#define ELF64_ST_TYPE(val) ELF32_ST_TYPE(val)
#define ELF64_ST_INFO(bind, type) ELF32_ST_INFO(bind, type)
#ifndef STT_SPARC_REGISTER
#define STT_SPARC_REGISTER 13
#endif
#ifndef R_ARM_THM_JUMP19
#define R_ARM_THM_JUMP19 51
#endif
#ifndef R_MIPS_LO16
#define R_MIPS_LO16 6
#endif
#ifndef R_MIPS_26
#define R_MIPS_26 4
#endif
#ifndef EF_ARM_EABIMASK
#define EF_ARM_EABIMASK 0xFF000000U
#endif
#ifndef EF_ARM_EABI_VERSION
#define EF_ARM_EABI_VERSION(flags) ((flags) & EF_ARM_EABIMASK)
#endif
#ifndef EF_ARM_ABI_FLOAT_SOFT
#define EF_ARM_ABI_FLOAT_SOFT 0x00000200U
#endif
#ifndef EF_ARM_ABI_FLOAT_HARD
#define EF_ARM_ABI_FLOAT_HARD 0x00000400U
#endif

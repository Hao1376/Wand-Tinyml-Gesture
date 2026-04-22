/* Entry Point */
ENTRY(Reset_Handler)

/* Specify the memory areas */
MEMORY
{
  RAM           (xrw) : ORIGIN = 0x20000000, LENGTH = 127K
  RESERVED_RAM  (rw)  : ORIGIN = 0x2001FC00, LENGTH = 1K
  CCMRAM        (xrw) : ORIGIN = 0x10000000, LENGTH = 64K
  BOOTLOADER    (rx)  : ORIGIN = 0x08000000, LENGTH = 32K
  METADATA      (rx)  : ORIGIN = 0x08008000, LENGTH = 16K
  UNUSED_ONE    (rx)  : ORIGIN = 0x0800C000, LENGTH = 16K
  WEIGHTS       (rx)  : ORIGIN = 0x08010000, LENGTH = 64K   /* 模型权重，可OTA */
  FLASH         (rx)  : ORIGIN = 0x08020000, LENGTH = 128K  /* APP */
  APP_BACKUP    (rx)  : ORIGIN = 0x08040000, LENGTH = 128K  /* APP B */
  TFLM_FRAME    (rx)  : ORIGIN = 0x08060000, LENGTH = 128K  /* TFLM框架 */
}

/* Highest address of the user mode stack */
_estack = ORIGIN(RAM) + LENGTH(RAM);    /* end of RAM */
_sstack = _estack - _Min_Stack_Size;
/* Generate a link error if heap and stack don't fit into RAM */
_Min_Heap_Size = 0x200;      /* required amount of heap  */
_Min_Stack_Size = 0x1000 ; /* 4KB: C++ .init_array + TFLM 初始化需要较深调用栈 */

/* Define output sections */
SECTIONS
{
    /* ============================================================ */
    /* 1. TFLM 代码段 - 0x08060000 */
    /* ============================================================ */
    .tflm_text 0x08060000 : AT(0x08060000)
    {
    _tflm_text_start = .;
    /* 只抓代码 */
    *libtflmicro.a:(.text .text.* .glue_7 .glue_7t)
    _tflm_text_end = .;
    } >TFLM_FRAME

    /* ============================================================ */
    /* 2. TFLM 数据段 - 紧跟在代码后面！(关键修改) */
    /* ============================================================ */
    .tflm_rodata :
    {
        _tflm_rodata_start = .;

        /* 
        * 关键一步：显式抓取 libtflmicro.a 的所有只读数据 
        * 这样数据就会和代码在同一个 128K 区域内，PC相对寻址就不会越界
        */
        *libtflmicro.a:(.rodata .rodata.* .constdata)
        
        /* 保持对齐 */
        . = ALIGN(4);
        _tflm_rodata_end = .;
    } >TFLM_FRAME

  /* ============================================================ */
  /* 1. 应用代码和常量 - 放到 FLASH 区域 (0x08020000) */
  /* ============================================================ */

  /* The startup code goes first into FLASH */
  .isr_vector :
  {
    KEEP(*(.isr_vector)) /* Startup code */
  } >FLASH

  /* The program code and other data goes into FLASH */
  /* 注意：排除 .tflm_text，避免和上面的规则冲突 */
  .text :
  {
    . = ALIGN(4);
    /* 修改点：排除 libtflmicro.a，防止重复链接 */
    *(EXCLUDE_FILE(*libtflmicro.a) .text)           
    *(EXCLUDE_FILE(*libtflmicro.a) .text*)          
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;
  } >FLASH

  /* C++ global constructors (init_array) - 必须包含，否则全局对象的构造函数不会被调用！ */
  .init_array :
  {
    . = ALIGN(4);
    PROVIDE(__init_array_start = .);
    KEEP(*(.init_array))
    KEEP(*(SORT(.init_array.*)))
    . = ALIGN(4);
    PROVIDE(__init_array_end = .);
  } >FLASH

  .fini_array :
  {
    . = ALIGN(4);
    KEEP(*(.fini_array))
    KEEP(*(SORT(.fini_array.*)))
    . = ALIGN(4);
  } >FLASH

  /* Constant data goes into FLASH */
  .rodata :
  {
    . = ALIGN(4);
    *(EXCLUDE_FILE(*libtflmicro.a) .rodata)         
    *(EXCLUDE_FILE(*libtflmicro.a) .rodata*)        
    . = ALIGN(4);
  } >FLASH

  /* Initialized data sections goes into RAM */
  .data :
  {
    . = ALIGN(4);
    _sdata = .;        /* create a global symbol at data start */
    *(.data)           /* .data sections */
    *(.data*)          /* .data* sections */
    *(.RamFunc)        /* .RamFunc sections */
    *(.RamFunc*)       /* .RamFunc* sections */

    . = ALIGN(4);
    _edata = .;        /* define a global symbol at data end */
  } >RAM AT> FLASH

  _sidata = LOADADDR(.data);

  /* CCM-RAM section (NOLOAD: ucHeap 是零初始化的 .bss 类型，不需要从 Flash 复制) */
  .ccmram (NOLOAD) :
  {
    . = ALIGN(4);
    _sccmram = .;
    *(.ccmram)
    *(.ccmram*)
    . = ALIGN(4);
    _eccmram = .;
  } >CCMRAM

  /* Uninitialized data section */
  .bss :
  {
    . = ALIGN(4);
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)

    . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
  } >RAM

  /* User_heap_stack section */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

  /* TFLite Model Weights (在 0x08010000) */
  .Tensorflow_weights :
  {
    . = ALIGN(4);
    KEEP(*(.Tensorflow_weights))
    . = ALIGN(4);
  } >WEIGHTS

  .boot_magic (NOLOAD) :
  {
      . = ALIGN(4);
      KEEP(*(.boot_magic))
      . = ALIGN(4);
  } >RESERVED_RAM

  /* Remove information from the standard libraries */
  /DISCARD/ :
  {
    libc.a:* ( * )
    libm.a:* ( * )
    libgcc.a:* ( * )
  }
}

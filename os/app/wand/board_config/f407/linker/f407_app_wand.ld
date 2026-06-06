ENTRY(Reset_Handler)


MEMORY
{
  RAM           (xrw) : ORIGIN = 0x20000000, LENGTH = 127K
  RESERVED_RAM  (rw)  : ORIGIN = 0x2001FC00, LENGTH = 1K
  CCMRAM        (xrw) : ORIGIN = 0x10000000, LENGTH = 64K   /* 推理数组 */
  BOOTLOADER    (rx)  : ORIGIN = 0x08000000, LENGTH = 32K   /*BOOTLOADER引导区*/
  METADATA      (rx)  : ORIGIN = 0x08008000, LENGTH = 16K   /*OTA结构体*/
  ERROR_MAIN    (rx)  : ORIGIN = 0x0800C000, LENGTH = 16K   /*AB区均失效的备用运行*/
  WEIGHTS       (rx)  : ORIGIN = 0x08010000, LENGTH = 64K   /*权重文件*/
  APP_A         (rx)  : ORIGIN = 0x08020000, LENGTH = 128K  /*APP A区*/
  APP_B         (rx)  : ORIGIN = 0x08040000, LENGTH = 128K  /*APP B区*/
  TFLM_FRAME    (rx)  : ORIGIN = 0x08060000, LENGTH = 128K  /*AI推理*/
}


_estack = ORIGIN(RAM) + LENGTH(RAM);    /*栈顶地址*/
_sstack = _estack - _Min_Stack_Size;    /*栈底地址*/


_Min_Heap_Size = 0x200;      /*最小堆大小*/
_Min_Stack_Size = 0x1000 ;   /*最小栈大小*/




/*设计思路：函数跳转BL与数据访问LDR之间的障碍，经过查询BL 指令跳转范围是 ±16MB。*/
/*而 LDR指令的范围是 LDR R0, [PC, #imm]，偏移量只有 ±4KB，因此会死机。避免“长跳转”惩罚*/
SECTIONS
{
    .tflm_text 0x08060000 : AT(0x08060000)  /*VMA == LMA。*/
    {
    _tflm_text_start = .;
    . = ALIGN(4);
    *libtflmicro.a:(.text .text.* .glue_7 .glue_7t)/*ARM 特有的“蹦床代码”,每个函数都是一个独立段*/
    . = ALIGN(4);
    _tflm_text_end = .;
    } >TFLM_FRAME

    /*链接器会自动把这段的起始地址，紧接在上一段（.tflm_text）的结束地址后面。*/

    .tflm_rodata :
    {
        _tflm_rodata_start = .;
        . = ALIGN(4);
        *libtflmicro.a:(.rodata .rodata.* .constdata)
        . = ALIGN(4);
        _tflm_rodata_end = .;
    } >TFLM_FRAME

    .isr_vector :
    {
        KEEP(*(.isr_vector))   /*禁止优化*/
    } >APP_A

    .text :/*代码段*/
    {
        . = ALIGN(4);
        *(EXCLUDE_FILE(*libtflmicro.a) .text)           
        *(EXCLUDE_FILE(*libtflmicro.a) .text*)          
        *(.glue_7)
        *(.glue_7t)
        *(.eh_frame)
        KEEP (*(.init))
        KEEP (*(.fini))
        . = ALIGN(4);
        _etext = .;
    } >APP_A

    /*这个是c++专用的全局对象的构造函数。*/
    .init_array :
    {
        . = ALIGN(4);
        PROVIDE(__init_array_start = .);
        KEEP(*(.init_array))
        KEEP(*(SORT(.init_array.*)))
        . = ALIGN(4);
        PROVIDE(__init_array_end = .);
    } >APP_A
    /*C++ 全局析构函数*/
    .fini_array :
    {
        . = ALIGN(4);
        KEEP(*(.fini_array))
        KEEP(*(SORT(.fini_array.*)))
        . = ALIGN(4);
    } >APP_A


    .rodata :/*只读数据段 const*/
    {
        . = ALIGN(4);
        *(EXCLUDE_FILE(*libtflmicro.a) .rodata)         
        *(EXCLUDE_FILE(*libtflmicro.a) .rodata*)        
        . = ALIGN(4);
    } >APP_A


    .data : /*数据段 已初始化的变量*/
    {
        . = ALIGN(4);
        _sdata = .;        
        *(.data)           
        *(.data*)          
        *(.RamFunc)       
        *(.RamFunc*)      

        . = ALIGN(4);
        _edata = .;       
    } >RAM AT> APP_A /*AT就是指定加载地址也就是FLASH，真正要读写变量，要去RAM里找*/

    _sidata = LOADADDR(.data);/*给启动文件指路,flash的起始点*/

    .ccmram (NOLOAD) :
    {
        . = ALIGN(4);
        _sccmram = .;
        *(.ccmram)
        *(.ccmram*)
        . = ALIGN(4);
        _eccmram = .;
    } >CCMRAM


    .bss : /*未初始化段 清零变量*/
    {
        . = ALIGN(4);
        _sbss = .;        
        __bss_start__ = _sbss;
        *(.bss)
        *(.bss*)
        *(COMMON)

        . = ALIGN(4);
        _ebss = .;         
        __bss_end__ = _ebss;
    } >RAM


    ._user_heap_stack (NOLOAD) :/*NOLOAD 关键字这表示这个段不需要被加载。它不占用 Flash 空间，也不包含任何初始数据。它只是告诉链接器：“在 RAM 里给我划这么一块地盘，大小是 _Min_Heap_Size + _Min_Stack_Size，但别往里面写东西。”*/
    {
        . = ALIGN(8);
        PROVIDE ( end = . );
        PROVIDE ( _end = . );
        . = . + _Min_Heap_Size;
        . = . + _Min_Stack_Size;
        . = ALIGN(8);
    } >RAM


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

    /DISCARD/ :
    {
        libc.a:* ( * )
        libm.a:* ( * )
        libgcc.a:* ( * )
    }
}

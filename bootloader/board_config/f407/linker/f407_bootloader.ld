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


_estack = ORIGIN(RAM) + LENGTH(RAM);
_sstack = _estack - _Min_Stack_Size;

_Min_Heap_Size = 0x400;     
_Min_Stack_Size = 0x400;


SECTIONS
{

  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector)) 
    . = ALIGN(4);
  } >BOOTLOADER


  .text :
  {
    . = ALIGN(4);
    *(.text)         
    *(.text*)         
    *(.glue_7)      
    *(.glue_7t)      
    *(.eh_frame)

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;       
  } >BOOTLOADER


  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)        
    *(.rodata*)    
    . = ALIGN(4);
  } >BOOTLOADER

  _siccmram = LOADADDR(.ccmram);


  .ccmram :
  {
    . = ALIGN(4);
    _sccmram = .;       
    *(.ccmram)
    *(.ccmram*)

    . = ALIGN(4);
    _eccmram = .;       
  } >CCMRAM AT> BOOTLOADER


  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;       
    *(.data)         
    *(.data*)         
    *(.RamFunc)      
    *(.RamFunc*)      
    *(.tdata .tdata.* .gnu.linkonce.td.*) 

    . = ALIGN(4);
    _edata = .;        
    PROVIDE(__data_end = .);
  } >RAM AT> BOOTLOADER




.metadata 0x08008000 :AT(0x08008000)
{
    . = ALIGN(4);
    KEEP(*(.metadata))
    . = ALIGN(4);
} > METADATA

  PROVIDE( __tdata_start = ADDR(.tdata) );
  PROVIDE( __tdata_size = __tdata_end - __tdata_start );

  PROVIDE( __data_start = ADDR(.data) );
  PROVIDE( __data_size = __data_end - __data_start );

  PROVIDE( __tdata_source = LOADADDR(.tdata) );
  PROVIDE( __tdata_source_end = LOADADDR(.tdata) + SIZEOF(.tdata) );
  PROVIDE( __tdata_source_size = __tdata_source_end - __tdata_source );

  PROVIDE( __data_source = LOADADDR(.data) );
  PROVIDE( __data_source_end = __tdata_source_end );
  PROVIDE( __data_source_size = __data_source_end - __data_source );

  .tbss (NOLOAD) : ALIGN(4)
  {
     /* This is used by the startup in order to initialize the .bss secion */
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.tbss .tbss.*)
    . = ALIGN(4);
    PROVIDE( __tbss_end = . );
  } >RAM

  PROVIDE( __tbss_start = ADDR(.tbss) );
  PROVIDE( __tbss_size = __tbss_end - __tbss_start );
  PROVIDE( __tbss_offset = ADDR(.tbss) - ADDR(.tdata) );

  PROVIDE( __tls_base = __tdata_start );
  PROVIDE( __tls_end = __tbss_end );
  PROVIDE( __tls_size = __tls_end - __tls_base );
  PROVIDE( __tls_align = MAX(ALIGNOF(.tdata), ALIGNOF(.tbss)) );
  PROVIDE( __tls_size_align = (__tls_size + __tls_align - 1) & ~(__tls_align - 1) );
  PROVIDE( __arm32_tls_tcb_offset = MAX(8, __tls_align) );
  PROVIDE( __arm64_tls_tcb_offset = MAX(16, __tls_align) );

  .bss (NOLOAD) : ALIGN(4)
  {
    *(.bss)
    *(.bss*)
    *(COMMON)

      . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
      PROVIDE( __bss_end = .);
  } >RAM
  PROVIDE( __non_tls_bss_start = ADDR(.bss) );

  PROVIDE( __bss_start = __tbss_start );
  PROVIDE( __bss_size = __bss_end - __bss_start );

  /* User_heap_stack section, used to check that there is enough RAM left */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

.boot_magic (NOLOAD) :
{
    . = ALIGN(4);        
    KEEP(*(.boot_magic))
    . = ALIGN(4);       
} >RESERVED_RAM






}

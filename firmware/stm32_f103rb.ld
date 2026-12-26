/* Linker script for BMU_Logic_V1 (STM32F103RBT6: 128 KiB flash, 20 KiB RAM).
 *
 * STM32F103RBT6 is a medium-density F1 part with 1 KiB flash pages:
 *   0x08000000  124 KiB  Application image (direct SWD flash)
 *   0x0801F000    2 KiB  Spare
 *   0x0801F800    1 KiB  libopeninv CAN1 map (CAN1_BLKNUM = 2)
 *   0x0801FC00    1 KiB  libopeninv parameter store (PARAM_BLKNUM = 1)
 *
 * If an openinverter 4 KiB bootloader is added later, change ORIGIN to
 * 0x08001000 and LENGTH to 120K.
 */
MEMORY
{
	rom (rx)    : ORIGIN = 0x08000000, LENGTH = 124K
	ram (rwx)   : ORIGIN = 0x20000000, LENGTH = 20K
}

/* Include the common Cortex-M linker script from libopencm3. */
INCLUDE cortex-m-generic.ld

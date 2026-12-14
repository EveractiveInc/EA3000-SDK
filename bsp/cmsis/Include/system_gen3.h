/**************************************************************************//**
 * @file     system_gen3.h
 * @brief    CMSIS Cortex-M0 Device Peripheral Access Layer Header File for
 *           Device Alta
 * @version  V5.00
 * @date     02. March 2016
 ******************************************************************************/

#ifndef SYSTEM_GEN3_H   /* ToDo: replace '<Device>' with your device name */
#define SYSTEM_GEN3_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

extern uint32_t SystemCoreClock;     /*!< System Clock Frequency (Core Clock)  */


/**
  \brief Setup the microcontroller system.

   Initialize the System and update the SystemCoreClock variable.
 */
extern void SystemInit (void);


/**
  \brief  Update SystemCoreClock variable.

   Updates the SystemCoreClock with current core Clock retrieved from cpu registers.
 */
extern void SystemCoreClockUpdate (void);


#ifdef __cplusplus
}
#endif

#endif /* SYSTEM_GEN3_H */

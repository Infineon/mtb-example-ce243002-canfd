/******************************************************************************
 * File Name:   main.c
 *
 * Description: This is the source code for the CAN FD inter-node communication.
 *
 * Related Document: See README.md
 *
 *
 *******************************************************************************
 * (c) 2026, Infineon Technologies AG, or an affiliate of Infineon
 * Technologies AG. All rights reserved.
 * This software, associated documentation and materials ("Software") is
 * owned by Infineon Technologies AG or one of its affiliates ("Infineon")
 * and is protected by and subject to worldwide patent protection, worldwide
 * copyright laws, and international treaty provisions. Therefore, you may use
 * this Software only as provided in the license agreement accompanying the
 * software package from which you obtained this Software. If no license
 * agreement applies, then any use, reproduction, modification, translation, or
 * compilation of this Software is prohibited without the express written
 * permission of Infineon.
 *
 * Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE
 * IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
 * INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF
 * THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A
 * SPECIFIC USE/PURPOSE OR MERCHANTABILITY.
 * Infineon reserves the right to make changes to the Software without notice.
 * You are responsible for properly designing, programming, and testing the
 * functionality and safety of your intended application of the Software, as
 * well as complying with any legal requirements related to its use. Infineon
 * does not guarantee that the Software will be free from intrusion, data theft
 * or loss, or other breaches ("Security Breaches"), and Infineon shall have
 * no liability arising out of any Security Breaches. Unless otherwise
 * explicitly approved by Infineon, the Software may not be used in any
 * application where a failure of the Product or any consequences of the use
 * thereof can reasonably be expected to result in personal injury.
 *******************************************************************************/

#include <stdio.h>
#include "cy_pdl.h"
#include "cybsp.h"
#include "cy_retarget_io.h"

/*******************************************************************************
 * Macros
 *******************************************************************************/
#define CANFD_NODE_1        (1u)
#define CANFD_NODE_2        (2u)
#define USE_CANFD_NODE      (CANFD_NODE_1)

#define CANFD_HW_CHANNEL    (0u)
#define CANFD_BUFFER_INDEX  (0u)

#define CANFD_DLC           (8u)

#define CANFD_INTERRUPT     (canfd_interrupts0_0_IRQn)

/*******************************************************************************
 * Global Variables
 *******************************************************************************/
/* This is a shared context structure, unique for each CAN FD channel */
static cy_stc_canfd_context_t canfd_context;

/* Variable which holds the button pressed status */
static volatile bool g_buttonIntrFlag = false;

/* Array to store the data bytes of the CAN FD frame */
static uint32_t canfd_dataBuffer[] =
{
    [CANFD_DATA_0] = 0x04030201u,
    [CANFD_DATA_1] = 0x08070605u,
};

/* Populate the configuration structure for CAN FD Interrupt */
const cy_stc_sysint_t canfd_irqConfig =
{
    /* Source of interrupt signal */
    .intrSrc = CANFD_INTERRUPT,
    /* Interrupt priority */
    .intrPriority = 1U,
};

const cy_stc_sysint_t btn_intr_config =
{
    /* Source of interrupt signal */
    .intrSrc = CYBSP_USER_BTN_IRQ,
    /* Interrupt priority */
    .intrPriority = 0U,
};

/*******************************************************************************
 * Function Prototypes
 *******************************************************************************/
/* CAN FD interrupt handler */
static void isr_canfd(void);

/* button press interrupt handler */
static void isr_buttonPress(void);

/*******************************************************************************
* Function Name: main
********************************************************************************
* Summary:
* This is the main function.
* 1. Initializes the BSP, UART (for retarget-io), CAN FD channel, and
*    interrupts (CAN FD RX and user button).
* 2. Sets the CAN FD TX buffer identifier based on USE_CANFD_NODE and
*    assigns the data buffer to the TX message buffer.
* 3. In the main loop, waits for the user button press interrupt flag.
*    When set, transmits a CAN FD frame via Cy_CANFD_UpdateAndTransmitMsgBuffer
*    and logs the transmission on the serial terminal.
*
* Parameters:
*  none
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result;

    cy_en_canfd_status_t status;

    result = cybsp_init();

    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Init UART for retarget-io to show ADC results on terminal */
    cy_stc_scb_uart_context_t uartContext;
    Cy_SCB_UART_Init(CYBSP_UART_HW, &CYBSP_UART_config, &uartContext);
    Cy_SCB_UART_Enable(CYBSP_UART_HW);
    cy_retarget_io_init(CYBSP_UART_HW);

    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    printf("===============================================================\r\n");
    printf("Welcome to CAN FD example\r\n");
    printf("===============================================================\r\n\n");

    printf("===============================================================\r\n");
    printf("CAN FD Node-%d\r\n", USE_CANFD_NODE);
    printf("===============================================================\r\n\n");


    /* Hook the interrupt service routine and enable the interrupt */
    (void)Cy_SysInt_Init(&canfd_irqConfig, &isr_canfd);

    NVIC_EnableIRQ(CANFD_INTERRUPT);

    (void)Cy_SysInt_Init(&btn_intr_config, &isr_buttonPress);

    NVIC_EnableIRQ(CYBSP_USER_BTN_IRQ);

    /* Enable global interrupts */
    __enable_irq();

    /* Initialze CAN FD Channel */
    status = Cy_CANFD_Init(CANFD_HW, CANFD_HW_CHANNEL, &CANFD_config,
                           &canfd_context);

    if (status != CY_CANFD_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Setting the TX identifier to match this node's number (0x01 for Node-1, 0x02 for Node-2) */
    CANFD_T0RegisterBuffer_0.id = USE_CANFD_NODE;

    /* Assign the user defined data buffer to CAN FD data area */
    CANFD_txBuffer_0.data_area_f = canfd_dataBuffer;

    for (;;)
    {
        /* Print node number that sent CAN FD frame if the button interrupt flag is set */
        if (true == g_buttonIntrFlag)
        {
            g_buttonIntrFlag = false;

            /* Sending CAN FD frame to other node */
            status = Cy_CANFD_UpdateAndTransmitMsgBuffer(CANFD_HW,
                                                         CANFD_HW_CHANNEL,
                                                         &CANFD_txBuffer_0,
                                                         CANFD_BUFFER_INDEX,
                                                         &canfd_context);

            printf("CAN FD Frame sent from Node-%d\r\n\r\n", USE_CANFD_NODE);
        }
    }
}

/*******************************************************************************
 * Function Name: isr_buttonPress
 ********************************************************************************
 * Summary:
 * This is the interrupt service routine for the user button (falling edge).
 * Clears the GPIO and NVIC pending interrupts, then sets the global flag
 * g_buttonIntrFlag to notify the main loop that a button press occurred.
 *
 * Parameters:
 *    None
 *
 *******************************************************************************/
static void isr_buttonPress(void)
{
    /* Clears the triggered pin interrupt */
    Cy_GPIO_ClearInterrupt(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN);

    NVIC_ClearPendingIRQ(CYBSP_USER_BTN_IRQ);

    /* Set button interrupt flag */
    g_buttonIntrFlag = true;
}

/*******************************************************************************
 * Function Name: isr_canfd
 ********************************************************************************
 * Summary:
 * This is the interrupt service routine for the CAN FD interrupt.
 * Delegates to Cy_CANFD_IrqHandler with the current channel number and
 * context, which in turn invokes registered callbacks (e.g. canfd_rx_callback).
 *
 * Parameters:
 *  none
 *
 *
 *******************************************************************************/
static void isr_canfd(void)
{
    /* Just call the IRQ handler with the current channel number and context */
    Cy_CANFD_IrqHandler(CANFD_HW, CANFD_HW_CHANNEL, &canfd_context);
}

/*******************************************************************************
 * Function Name: canfd_rx_callback
 ********************************************************************************
 * Summary:
 * This is the callback function for CAN FD reception, invoked from the
 * CAN FD IRQ handler. If the received message is valid and is a data frame
 * (not RTR), it:
 * 1. Toggles the user LED.
 * 2. Extracts the DLC and identifier from the received buffer.
 * 3. Copies the received data bytes into a local uint8_t buffer via memcpy.
 * 4. Logs the received data length, identifier, and payload bytes on the
 *    serial terminal.
 *
 * Parameters:
 *    msg_valid                     Message received properly or not
 *    msg_buf_fifo_num              RxFIFO number of the received message
 *    canfd_rx_buf                  Message buffer
 *
 *******************************************************************************/
void canfd_rx_callback(bool msg_valid,
                       uint8_t msg_buf_fifo_num,
                       cy_stc_canfd_rx_buffer_t *canfd_rx_buf)
{
    if (true == msg_valid)
    {
        /* Checking whether the frame received is a data frame */
        if (CY_CANFD_RTR_DATA_FRAME == canfd_rx_buf->r0_f->rtr)
        {
            /* Toggle the user LED on reception of a CAN FD frame */
            Cy_GPIO_Inv(CYBSP_USER_LED_PORT, CYBSP_USER_LED_PIN);

            /* Variable to hold the data length code of the CAN FD frame */
            uint32_t canfd_dlc = canfd_rx_buf->r1_f->dlc;

            /* Variable to hold the Identifier of the CAN FD frame */
            uint32_t canfd_id = canfd_rx_buf->r0_f->id;

            printf("%d bytes received from Node-%d with identifier %d\r\n\r\n",
                   (int)canfd_dlc,
                   (int)canfd_id,
                   (int)canfd_id);

            /* Array to hold the data bytes of the CAN FD frame */
            uint8_t canfd_data_buffer[CANFD_DLC];

            /* Copy the received data bytes from the CAN FD buffer to a local buffer */
            memcpy(canfd_data_buffer, canfd_rx_buf->data_area_f, canfd_dlc);

            printf("Rx Data : ");

            /* Log the received data bytes on the terminal */
            for (uint8_t msg_idx = 0u; msg_idx < canfd_dlc; msg_idx++)
            {
                printf(" %d ", canfd_data_buffer[msg_idx]);
            }

            printf("\r\n\r\n");
        }
    }
}

/* [] END OF FILE */

#include <stdio.h>
#include <assert.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/btstack_flash_bank.h"
#include "pico/flash.h"

#include "FreeRTOS.h"
#include "task.h"

#define MAIN_TASK_PRIORITY (tskIDLE_PRIORITY + 2UL)
#define MAIN_TASK_STACK_SIZE configMINIMAL_STACK_SIZE

#define EXAMPLE_FLASH_TOTAL_SIZE (FLASH_SECTOR_SIZE * 2u)
#define EXAMPLE_FLASH_STORAGE_OFFSET (PICO_FLASH_BANK_STORAGE_OFFSET - EXAMPLE_FLASH_TOTAL_SIZE)
#define EXAMPLE_FLASH_WRITE_TIMEOUT (UINT32_MAX)

typedef struct flash_data
{
    bool not_initalized;
} __attribute__((aligned(FLASH_PAGE_SIZE))) flash_data;

static const flash_data *flash_target_contents =
    (const flash_data *)(XIP_BASE + EXAMPLE_FLASH_STORAGE_OFFSET);

static const flash_data flash_defaults = {
    .not_initalized = 0,
};

static void __not_in_flash_func(call_flash_range_erase)(void *param)
{
    (void)param;

    flash_range_erase(EXAMPLE_FLASH_STORAGE_OFFSET, EXAMPLE_FLASH_TOTAL_SIZE);
}

static void __not_in_flash_func(call_flash_range_program)(void *param)
{
    (void)param;

    flash_range_program(EXAMPLE_FLASH_STORAGE_OFFSET, (uint8_t *)&flash_defaults,
                        sizeof(flash_data));
}

void write_flash_data()
{
    int err;
    if ((err = flash_safe_execute(call_flash_range_erase, NULL,
                                  EXAMPLE_FLASH_WRITE_TIMEOUT)) != PICO_OK)
    {
        printf("[%d] Failed to erase flash\n", err);
        xTaskResumeAll();
        return;
    }
    printf("Flash erased\n");
    if ((err = flash_safe_execute(call_flash_range_program, NULL,
                                  EXAMPLE_FLASH_WRITE_TIMEOUT)) != PICO_OK)
    {
        printf("[%d] Failed to program flash\n", err);
        xTaskResumeAll();
        return;
    }
    printf("Flash programmed\n");
}

int flash_init()
{
    extern char __flash_binary_end;
    assert(((uintptr_t)&__flash_binary_end - XIP_BASE <=
            EXAMPLE_FLASH_STORAGE_OFFSET));

    if (flash_target_contents->not_initalized)
    {
        printf("Flash not initialized, setting to default values\n");
        write_flash_data();
    }
    printf("Flash initialization successful\n");
    return PICO_OK;
}

void main_task(__unused void *params)
{
    hard_assert(cyw43_arch_init() == PICO_OK);
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);

    hard_assert(flash_init() == PICO_OK);

    while (true)
        ;
}

void vLaunch(void)
{
    TaskHandle_t pxMainTask;
    xTaskCreate(main_task, "MainThread", MAIN_TASK_STACK_SIZE, NULL, MAIN_TASK_PRIORITY, &pxMainTask);
    vTaskCoreAffinitySet(pxMainTask, 0x01);

    vTaskStartScheduler();
}

int main()
{
    stdio_init_all();

    vLaunch();

    return 0;
}

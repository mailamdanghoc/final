/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * <h2><center>&copy; Copyright (c) 2023 STMicroelectronics.
 * All rights reserved.</center></h2>
 *
 * This software component is licensed by ST under BSD 3-Clause license,
 * the "License"; You may not use this file except in compliance with the
 * License. You may obtain a copy of the License at:
 *                        opensource.org/licenses/BSD-3-Clause
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "spi.h"
#include "tim.h"
#include "gpio.h"
#include "fsmc.h"

#include <math.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "software_timer.h"
#include "led_7seg.h"
#include "button.h"
#include "lcd.h"
#include "picture.h"

#include "flappy.h"
#include "snake.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
//typedef enum {
//    STATE_MENU,
//    STATE_GAME_FLAPPY,
//    STATE_GAME_SNAKE,
//} APP_STATE;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MENU_ITEM_COUNT 2
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
APP_STATE app_state = STATE_MENU;
static int menu_index = 0; // 0 = Flappy, 1 = Snake, 2 = Pacman
static int prev_menu_index = -1;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void init_system();
void menu_display_init();
void menu_process();
uint8_t is_button_enter();
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
uint8_t button_up(void) {
  if (button_count[3] > 0) {
    return 1;
  }
  return 0;
}

uint8_t button_down(void) {
  if (button_count[7] > 0) {
    return 1;
  }
  return 0;
}

//void menu_display(void) {
//    // Xóa màn hình menu
//    lcd_clear(MENU_BG_COLOR);
//
//    int cx = lcddev.width / 2;
//    int cy = lcddev.height / 2;
//
//    // Tiêu đề menu
//    lcd_show_string(cx - 90, 30, "== GAME MENU ==", MENU_TEXT_COLOR, MENU_BG_COLOR, 24, 0);
//
//    // Game list + con trỏ
//    if (menu_index == 0) {
//        lcd_show_string(cx - 70, cy - 15, "> Flappy Bird", MENU_HIGHLIGHT_COLOR, MENU_BG_COLOR, 16, 0);
//        lcd_show_string(cx - 50, cy + 5, "Snake", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
//    } else {
//        lcd_show_string(cx - 50, cy - 15, "Flappy Bird", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
//        lcd_show_string(cx - 70, cy + 5, "> Snake", MENU_HIGHLIGHT_COLOR, MENU_BG_COLOR, 16, 0);
//    }
//
//    // Hướng dẫn
//    lcd_show_string(20, lcddev.height - 60, "UP/DOWN = Move", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
//    lcd_show_string(20, lcddev.height - 40, "E = Select", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
//}
//
//
//
//void menu_process(void) {
//    if (button_up()) {
//        if (menu_index > 0) menu_index--;
//        menu_display();
//    }
//    if (button_down()) {
//        if (menu_index < MENU_ITEM_COUNT - 1) menu_index++;
//        menu_display();
//    }
//    if (is_button_enter()) {
//        switch (menu_index) {
//            case 0:
//                flappy_init();
//                app_state = STATE_GAME_FLAPPY;
//                break;
//            case 1:
//                snake_init();
//                app_state = STATE_GAME_SNAKE;
//                break;
//        }
//    }
//}

void menu_draw_cursor() {
    int cx = lcddev.width / 2;
    int cy = lcddev.height / 2;

    // Xoá con trỏ cũ
    if (prev_menu_index >= 0) {
        int y_old = (prev_menu_index == 0) ? cy - 15 : cy + 5;
        lcd_show_string(cx - 70, y_old, ">", MENU_BG_COLOR, MENU_BG_COLOR, 16, 0);
        // Đồng thời đổi lại màu chữ cũ về MENU_TEXT_COLOR
        if (prev_menu_index == 0)
            lcd_show_string(cx - 50, cy - 15, "Flappy Bird", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
        else
            lcd_show_string(cx - 50, cy + 5, "Snake", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
    }

    // Vẽ con trỏ mới
    int y_new = (menu_index == 0) ? cy - 15 : cy + 5;
    lcd_show_string(cx - 70, y_new, ">", MENU_HIGHLIGHT_COLOR, MENU_BG_COLOR, 16, 0);

    // Đổi màu chữ đang được chọn thành highlight
    if (menu_index == 0)
        lcd_show_string(cx - 50, cy - 15, "Flappy Bird", MENU_HIGHLIGHT_COLOR, MENU_BG_COLOR, 16, 0);
    else
        lcd_show_string(cx - 50, cy + 5, "Snake", MENU_HIGHLIGHT_COLOR, MENU_BG_COLOR, 16, 0);

    prev_menu_index = menu_index;
}

void menu_display_init(void) {
    // Vẽ tĩnh: background, tiêu đề, hướng dẫn
    lcd_clear(MENU_BG_COLOR);

    int cx = lcddev.width / 2;
    int cy = lcddev.height / 2;

    // Tiêu đề menu
    lcd_show_string(cx - 90, 30, "== GAME MENU ==", MENU_TEXT_COLOR, MENU_BG_COLOR, 24, 0);

    // Vẽ tên game (lần đầu không highlight)
    lcd_show_string(cx - 50, cy - 15, "Flappy Bird", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
    lcd_show_string(cx - 50, cy + 5, "Snake", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);

    // Hướng dẫn
    lcd_show_string(20, lcddev.height - 60, "UP/DOWN = Move", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);
    lcd_show_string(20, lcddev.height - 40, "E = Select", MENU_TEXT_COLOR, MENU_BG_COLOR, 16, 0);

    // Lưu chỉ số trước đó
    prev_menu_index = menu_index;
    menu_draw_cursor();
}

void menu_process(void) {
    if (button_up()) {
        if (menu_index > 0) menu_index--;
        menu_draw_cursor();
    }
    if (button_down()) {
        if (menu_index < MENU_ITEM_COUNT - 1) menu_index++;
        menu_draw_cursor();
    }
    if (is_button_enter()) {
        switch (menu_index) {
            case 0:
                flappy_init();
                app_state = STATE_GAME_FLAPPY;
                break;
            case 1:
                snake_init();
                app_state = STATE_GAME_SNAKE;
                break;
        }
    }
}

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void) {
	/* USER CODE BEGIN 1 */

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* Configure the system clock */
	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	/* Initialize all configured peripherals */
	MX_GPIO_Init();
	MX_TIM2_Init();
	MX_TIM4_Init();
	MX_SPI1_Init();
	MX_FSMC_Init();
	/* USER CODE BEGIN 2 */
	init_system();

	/* USER CODE END 2 */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1) {
	    if (timer2_flag) {
	        timer2_flag = 0;
	        button_scan();

	        switch (app_state) {
	        case STATE_MENU:
	            menu_process();
	            break;

	        case STATE_GAME_FLAPPY:
	            flappy_process();
	            break;

	        case STATE_GAME_SNAKE:
	            snake_process();
	            break;
	        }
	    }
	}

	/* USER CODE END WHILE */

	/* USER CODE BEGIN 3 */
	/* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
	RCC_OscInitTypeDef RCC_OscInitStruct = { 0 };
	RCC_ClkInitTypeDef RCC_ClkInitStruct = { 0 };

	/** Configure the main internal regulator output voltage
	 */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
	RCC_OscInitStruct.PLL.PLLM = 8;
	RCC_OscInitStruct.PLL.PLLN = 168;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
	RCC_OscInitStruct.PLL.PLLQ = 4;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
			| RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV4;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) {
		Error_Handler();
	}
}

/* USER CODE BEGIN 4 */
void init_system() {
	button_init();
	led_7seg_init();
	lcd_init();

	timer2_init();
	timer2_set(50);

	timer4_init();
	timer4_set(1);

	app_state = STATE_MENU;
	menu_display_init();
}

/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void) {
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1) {
	}
	/* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

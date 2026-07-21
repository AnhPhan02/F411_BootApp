#include"main.h"

uint32_t systick_cnt = 0;

void SysTick_Handler()
{
	systick_cnt++;
}
void system_tick_init()
{
	uint32_t* CSR = (uint32_t* )0xe000e010;
	uint32_t* RVR = (uint32_t* )0xe000e014;
	*RVR = 15999;
	*CSR |= (1<<1)|(1<<0)|(1<<2);
}


void Leds_init(){
	__HAL_RCC_GPIOD_CLK_ENABLE();

	uint32_t* GPIOD_MODER = (uint32_t*)(0x40020C00 + 0x00);
	*GPIOD_MODER &= ~(0xFF << 24); // reset Pod_D
	*GPIOD_MODER |= (0b01 << 24) |(0b01 << 26) |(0b01 << 28) | (0b01 << 30); // set GPOM
	uint32_t* GPIO_OTYPER = (uint32_t*)(0x40020C00 + 0x04);
	*GPIO_OTYPER &= ~(0b1111 << 12);
}

typedef enum{
	LED_0, lED_1,LED_2,LED_3
};

void Leds_ctrl(int led_num, int led_state){
	uint32_t* GPIO_ODR = (uint32_t*)(0x40020C00 +0x14);
	if(led_state == 1){
		*GPIO_ODR |= (1 << (12+led_num));
	}
	else
	{
		*GPIO_ODR &= ~(1 << (12+led_num));
	}
}

void button_init()
{
	__HAL_RCC_GPIOA_CLK_ENABLE();
	uint32_t* GPIOA_MODER = (uint32_t*)(0x40020000+0x00);
	uint32_t* GPIOA_PUPDR =(uint32_t*)(0x40020000+0x0C);
	*GPIOA_MODER &= ~(0b11<<0);
	*GPIOA_PUPDR &= ~(0b11<<0);
}

char button_get_state()
{
	uint32_t* GPIOA_IDR = (uint32_t*)(0x40020000+0x10);
	char button_state = 0;
	button_state = (*GPIOA_IDR >> 0) & 1;
	return button_state;
}


void Custom_delay(uint32_t mSec)
{
	systick_cnt = 0;
	while(systick_cnt < mSec);
}


int main()
{
		Leds_init();
		button_init();
		system_tick_init();
		uint32_t* reset_handler_address;
		void (*reset_handler_func)();
		if(button_get_state() == 1)
		{
			reset_handler_address = 0x08004004;
		}
		else{
			reset_handler_address = 0x08008004;
		}
		reset_handler_func = *reset_handler_address;
		reset_handler_func();
}

/*
 * PWM.H
 *
 *  Created on: Apr 8, 2023
 *      Author: Alcides Ramos
 */
//en el main
/*
 PWM_init(&htim1, PWM1_CH);//timer y canal a configurar
 PWM_init(&htim1, PWM2_CH);
//si usa compelmentario
     PWM_init_comple(&htim1, PWM1_CH);//Inicializamos modo complementario

*/
// en el while
/*
 PWM_valor(&PWM1, 50);//canal y valor
 PWM_valor(&PWM2, 100);

*/


#include "main.h"


#ifndef LIBRERIAS_PWM_H_
#define LIBRERIAS_PWM_H_


//SmartDose: TIM5 a 20 kHz mueve las 4 bobinas del motor 1 (PA0..PA3)
extern TIM_HandleTypeDef htim5;
#define PWMT	 htim5   // timer usado
#define PWMTIM 	 TIM5//registro timar usado


//canales pwm a usar

///pwm1
#define PWM1_CH     TIM_CHANNEL_1   //canal de pwm1   (PA0 = M1_IN4)
#define PWM1 		TIM5->CCR1  //registro del timer usado y canal

//pwm2
#define PWM2_CH 	TIM_CHANNEL_2  //canal pwm2      (PA1 = M1_IN3)
#define PWM2 		TIM5->CCR2  //registro cilco util canal2 y


//pwm3
#define PWM3_CH 	TIM_CHANNEL_3  //canal pwm3      (PA2 = M1_IN2)
#define PWM3 		TIM5->CCR3  //registro cilco util canal3 y

//pwm4 (SmartDose: el motor necesita 4 canales)
#define PWM4_CH 	TIM_CHANNEL_4  //canal pwm4      (PA3 = M1_IN1)
#define PWM4 		TIM5->CCR4  //registro cilco util canal4

void PWM_init(TIM_HandleTypeDef *serv,uint16_t canal);
void PWM_init_comple(TIM_HandleTypeDef *serv,uint16_t canal);

void PWM_valor(uint32_t *canal,float valor);



#endif /* LIBRERIAS_PWM_H_ */

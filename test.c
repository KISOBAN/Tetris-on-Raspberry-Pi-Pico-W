/*
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "event_groups.h"
#include "queue.h"
#include "semphr.h"
*/
#include "include/FreeRTOSConfig.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "croutine.h"
#include "task.h"
#include "semphr.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/timer.h"
#include "hardware/ticks.h"
#include "hardware/pwm.h"
#include "hardware/i2c.h"
#include "pico/binary_info.h"
#include "ssd1306/ssd1306.h"
#include <stdlib.h>
#include <stdbool.h>
#define SDA 0
#define SCL 1
#define bottomx 125
#define topx 20
#define righty 5
#define rightx 55
volatile bool trafficflag = false;
volatile bool repeating_timer_fired = false;
const int blueLED = 12;
const int redLED = 13;
const int left = 9;
const int right = 8;
static int randindex;

// Tetris Board Corners 
// Top Right - (20,5)
// Top Left - (20,55)
// Bottom Right - (125,5)
// Bottom Left - (125,55)
SemaphoreHandle_t i2c_mutex;

static int tetrisboard[21][11] = {   {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0},
                                     {0,0,0,0,0,0,0,0,0,0}};
                               
struct tetris_block{
        char type;               
        uint8_t xpos; // xposition relative to the tetris board array declared above
        uint8_t ypos; // yposition relative to the tetris board array declared above
        };

static struct current_block;
const char tetrisblock[] = {'I','L','S','T','Z'};
static struct render_area frame_area = {
        start_col: 0,
        end_col : SSD1306_WIDTH - 1,
        start_page : 0,
        end_page : SSD1306_NUM_PAGES - 1
        };
               
QueueHandle_t xQueue;  
BaseType_t xqueueStatus; // Queue Status
uint8_t buf[SSD1306_BUF_LEN];                                            

//draws the initial tetris board

void i2c_setup(void){
    i2c_init(i2c0, 400000); // default i2c bus
    gpio_set_function(SDA, GPIO_FUNC_I2C);
    gpio_set_function(SCL, GPIO_FUNC_I2C);
    gpio_pull_up(SDA); // i2c is open drain so pull up resistors are needed
    gpio_pull_up(SCL);
    bi_decl(bi_2pins_with_func(SDA, SCL, GPIO_FUNC_I2C));
    bi_decl(bi_program_description("SSD1306 OLED driver I2C example for the Raspberry Pi Pico"));
    i2c_mutex = xSemaphoreCreateMutex();
 }  
   
void Display_setup(){ 
   xSemaphoreTake(i2c_mutex, portMAX_DELAY);
   SSD1306_init();
   calc_render_area_buflen(&frame_area);

    // zero the entire display

    memset(buf, 0, SSD1306_BUF_LEN);
    render(buf, &frame_area);

    // intro sequence: flash the screen 3 times
    for (int i = 0; i < 3; i++) {
        SSD1306_send_cmd(SSD1306_SET_ALL_ON);    // Set all pixels on
        sleep_ms(1000);
        SSD1306_send_cmd(SSD1306_SET_ENTIRE_ON); // go back to following RAM for pixel state
        sleep_ms(1000);
    }

//Tetris board is 11 squares wide and 20 squares long

//board starts at (20,5) (top right corner of board) and ends at (125,55) (bottom left corner of board)
// last square starts at (20,10
//draw vertical lines of tetris board (10 squares wide)
  for (int i = 0;i<11;i++)
    DrawLine(buf, 20, 5+5*i, 125, 5+5*i, true);
    
//draw horizontal lines of tetris board (20 squares long)
 for (int i = 0;i<22;i++)
    DrawLine(buf, 20+5*i, 5, 20+5*i, 55, true);
    

char *text[] = {"Score: "};
char* text1[] = {"Level: "};
for (uint i = 0 ;i < count_of(text); i++){
        WriteString(buf, 4, 56, text[i]);
        WriteString(buf, 70, 56, text1[i]);
        }
render(buf, &frame_area);

xSemaphoreGive(i2c_mutex);
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    /* Prevent unused parameter compiler warnings */
    (void)xTask;
    (void)pcTaskName;
    gpio_put(redLED,1);
    /* Trap the CPU here so you can inspect pcTaskName in a debugger */
    taskDISABLE_INTERRUPTS();
    for( ;; );
}
//blocks are 5 pixels by 5 pixels
//due to nature of display, blocks are drawn from right to left if viewed from tetris board

void DrawSquare(int x, int y, bool value){ // value is denoted 1 for painting the pixels and 0 for removing those said pixels
  for (int i = 0;i<5;i++){
  for (int j = 0;j<5;j++){
    SetPixel(buf, x+i, y+j, value); 
    if ((x+i)%5 == 0 || (y+j)%5 == 0)
      SetPixel(buf, x+i, y+j, true); 
  }
  }
}
//will either draw or erase a block of a given block type
void DrawBlock(int x,int y, bool value, char blocktype){

switch(blocktype){
  case 'I':
  for(int i = 0;i<4;i++)
    DrawSquare(x,y+5*i,value);
    break;
  
  case 'S':
    for(int i = 0;i<4;i++){
      if(i/2 < 1)
        DrawSquare(x,y+5*i,value);
      else
        DrawSquare(x+5,y+5*(i-1),value);
        }
    break;

  case 'T':
    for(int i = 0;i<4;i++){
      if(i<3)
        DrawSquare(x,y+5*i,value);
      else
        DrawSquare(x+5,y+5,value);
        }
    break;
    
  case 'L':
    for(int i = 0;i<4;i++){
      if(i<3)
        DrawSquare(x,y+5*i,value);
      else
        DrawSquare(x+5,y+10,value);
        }
    break;

  case 'Z':
    for(int i = 0;i<4;i++){
      if(i/2 < 1)
        DrawSquare(x,y+5*i,value);
      else
        DrawSquare(x+5,y-5*(i-2),value);
        }
    break;
    default:
    break;
    }
  //render(buf, &frame_area);
  }
    
void checkcollision(char block, int xpos, int ypos){
  switch(block){
    case 'T':
        break;                      
    
}
}
//simple animation to control a randomly generated tetris block
int animate(int x, int y, char block, uint8_t direction){


 switch(direction){
  case 1: //move block left
    DrawBlock(x,y,false,block); //erases the block at the current position
    vTaskDelay(pdMS_TO_TICKS(1000));

    DrawBlock(x,y+=5,true,block);//draws the block at the current position
  break;
  case 2: //move the right
    DrawBlock(x,y,false,block); //erases the block at the current position
    vTaskDelay(pdMS_TO_TICKS(1000));

    DrawBlock(x,y-=5,true,block);//draws the block at the current position
    break;
  default: //move the block down
    //if (checkcollision)
    // lock block in place
    // break;
    //else
    // move down
    DrawBlock(x,y,false,block); //erases the block at the current position
    vTaskDelay(pdMS_TO_TICKS(1000));

    DrawBlock(x+=5,y,true,block);//draws the block at the current position
    break;

  }
  return 1;
}


/* Simple FREERTOS TASK MANAGEMENT */

//generate a random block and animate it downwards
void vAnimateBlock(void *pvParameters){
i2c_setup();
Display_setup();
int x;
    for (;;)
    {x = 20;
        if (xSemaphoreTake(i2c_mutex, portMAX_DELAY) == pdTRUE)
        { randindex = rand() % 5; 
          
            // Clear the framebuffer
            //memset(buf, 0, SSD1306_BUF_LEN);

            // Set exactly one pixel

            while(animate(x, 15, tetrisblock[randindex], 0) && x < bottomx-15){
                      render(buf, &frame_area);
                      x+=5;
                      }
            // Send the updated framebuffer to the OLED


            xSemaphoreGive(i2c_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
/*   
   xSemaphoreTake(i2c_mutex, portMAX_DELAY);
for(;;){
  
      randindex = rand()%5;
      SetPixel(buf, 14, 4, true);
      render(buf,&frame_area);
      gpio_put(blueLED,1);
      //DrawBlock(20,5, true, tetrisblock[randindex]);
      gpio_put(blueLED,0);
      vTaskDelay(pdMS_TO_TICKS(1000));
      gpio_put(blueLED,1);
      //Receive speed value from Queue and write it on the display
      BaseType_t xStatus;
      uint8_t direction;
      const TickType_t xTicksToWait = pdMS_TO_TICKS( 100 );
      xStatus = xQueueReceive(xQueue, &direction, xTicksToWait );

      if( (xStatus == pdPASS) )
         animate(20, 5, tetrisblock[randindex], direction);
       else if (uxQueueMessagesWaiting(xQueue) == 0)
        animate(20, 5, tetrisblock[randindex], 0); //animate downwards if queue is empty.
      gpio_put(blueLED,0);
      sleep_ms(5000);
      gpio_put(blueLED,0);


  vTaskDelay(pdMS_TO_TICKS(1000)); 
    }
    gpio_put(blueLED,0);
    */
          //gpio_put(blueLED,0);
      //vTaskDelay(pdMS_TO_TICKS(1000));
   // }
   // xSemaphoreGive(i2c_mutex);
   // }
}


void vUserInput(void *pvParameters){
  xqueueStatus
  gpio_put(redLED,1);
  const TickType_t xTicksToWait = pdMS_TO_TICKS( 100 );
  // calculate speed and send it to the Queue
  // 1 for left and 0 for right
  uint8_t buttonpress;
  //!gpio_get(left) returns 1 if pressed and gpio_get(right) is 0 if pressed.
  // if leftbutton pressed then button press = 1
  // if rightbutton pressed then button press = 0
  // if both unpressed then button press = 0

  xStatus = xQueueSendToBack(xQueue, &buttonpress, xTicksToWait);
  if(xStatus == pdPASS )
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
 /* The send operation could not complete because the queue was full-
 this must be an error as the queue should never contain more than
 one item! */
   }
   gpio_put(redLED,0);
}

//void Userinput(void *pvParameters){

int main(){
    xQueue = xQueueCreate(5, sizeof(uint8_t));
    struct repeating_timer timer;
    gpio_init(redLED);
    gpio_init(blueLED);
    gpio_init(left);
    gpio_init(right);
    
    gpio_set_dir(redLED,GPIO_OUT);
    gpio_set_dir(blueLED,GPIO_OUT);
    
    gpio_set_dir(left,GPIO_IN);
    gpio_set_dir(right,GPIO_IN);



  //pwm_set_freq_duty(fi, 20000);

  stdio_init_all();
  

   xTaskCreate(
        vAnimateBlock,
        "AnimateBlock",
        4096,
        NULL,
        3,              // Task priority "Higher number means higher priority"
        NULL
    );
 
    
    //pwm_set_gpio_level(fi, 0.08*65535);

 /*  xTaskCreate(
        vRedLED,       // Function that implements the task
        "LED Blink",    // Text name for debugging
        128,            // Stack size in words
        NULL,           // Parameter passed into the task
        2,              // TASK PRIORITY: "HIGHER NUMBER MEANS HIGHER PRIORITY
        NULL            // Task handle
    );

    // 2. Create the blue led Task with a HIGHER priority
    xTaskCreate(
        vBlueLED,
        "Blue",
        128,
        NULL,
        2,              // Task priority "Higher number means higher priority"
        NULL
    );
*/

 
    // 3. Start the RTOS Scheduler
    // The kernel now takes control of CPU execution time
    vTaskStartScheduler();
    while (1);

    return 0;
 }


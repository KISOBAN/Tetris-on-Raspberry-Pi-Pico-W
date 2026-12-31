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

volatile bool leftbuttonFlag = false;
volatile bool rightbuttonFlag = false;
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
BaseType_t xStatus; // Queue Status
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
  
//translate the pixel coordinates to the matrix coordinates to be used for indexing in the 'tetrisboard' matrix
int getRow(int xpos){
  return (xpos/5 - 4);
  }
int getColumn(int ypos){
  return (11 - ypos/5);
  }
  
  //checks for collision (returns true if found else returns false)
bool checkcollision(char block, int xpos, int ypos){
int row = getRow(xpos);
int column = getColumn(ypos);

  switch(block){
    case 'T':
      //check vertical collision from right to left of current block
        if (tetrisboard[row+1][column] == 1 || tetrisboard[row+2][column-1] == 1 || tetrisboard[row+1][column-2] == 1)
          return true;
      //check horizontal collision
        if( (tetrisboard[row][column-3] == 1) || (tetrisboard[row][column+1] == 1) )
          return true;
        break;  
        
        
      case 'Z':
            //check vertical collision from right to left of current block
        if (tetrisboard[row+2][column] == 1 || tetrisboard[row+1][column-1] == 1 || tetrisboard[row+2][column+1] == 1)
            return true;
            //check horizontal collision
        if (tetrisboard[row][column-2] == 1 || tetrisboard[row][column-1] == 1 || tetrisboard[row+1][column+2] == 1)
            return true;
}
}
//simple animation to control a randomly generated tetris block
int animate(int x, int y, char block, int direction){


 switch(direction){
  case 1: //move block left
    DrawBlock(x,y,false,block); //erases the block at the current position
    vTaskDelay(pdMS_TO_TICKS(1000));

    DrawBlock(x,y+=5,true,block);//draws the block at the current position
  break;
  case -1: //move the right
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
int y;
int direction;
    for (;;)
    {x = 20;
     y = 15;
        if (xSemaphoreTake(i2c_mutex, portMAX_DELAY) == pdTRUE)
        { randindex = rand() % 5; 
          
            // Clear the framebuffer
            //memset(buf, 0, SSD1306_BUF_LEN);

            // Set exactly one pixel

            while(x < bottomx-15){
              if (xQueueReceive(xQueue, &direction , pdMS_TO_TICKS(100)) == errQUEUE_EMPTY){
                animate(x, y, tetrisblock[randindex], 0); // animate downwards
                x+=5;
                }
              else{
                animate(x, y, tetrisblock[randindex], direction);
                y+=(direction*5);
                  }
                  render(buf, &frame_area);
                  
                      }
            // Send the updated framebuffer to the OLED


            xSemaphoreGive(i2c_mutex);
        }


    }
  }

static TaskHandle_t xUserInputTask;



void vUserInput(void *pvParameters){
int buttonpress;
  for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        
        if (leftbuttonFlag){
          leftbuttonFlag = false;
          buttonpress = 1;
        }
        else if (rightbuttonFlag){
          rightbuttonFlag = false;
          buttonpress = -1;

          }
        if (xQueueSend(xQueue, &buttonpress, pdMS_TO_TICKS(100)) == pdPASS)
          gpio_put(blueLED,1);

        /* Handle event */
    }
}

void vButtonISR(uint gpio, uint32_t events) {

    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (gpio == left)
      leftbuttonFlag = true;
    else if (gpio == right)
      rightbuttonFlag = true;
    vTaskNotifyGiveFromISR(xUserInputTask, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}


int main(){
    xQueue = xQueueCreate(5, sizeof(int));
    struct repeating_timer timer;
    gpio_init(redLED);
    gpio_init(blueLED);
    gpio_init(left);
    gpio_init(right);
    
    gpio_set_dir(redLED,GPIO_OUT);
    gpio_set_dir(blueLED,GPIO_OUT);
    
    gpio_set_dir(left,GPIO_IN);
    gpio_set_dir(right,GPIO_IN);
    gpio_pull_up(left);
    gpio_pull_up(right);

    gpio_set_irq_enabled_with_callback(left, GPIO_IRQ_EDGE_FALL, true, vButtonISR);
    gpio_set_irq_enabled_with_callback(right, GPIO_IRQ_EDGE_FALL, true, vButtonISR);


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
 
      xTaskCreate(
        vUserInput,
        "UserInputTask",
        1024,
        NULL,
        3,              // Task priority "Higher number means higher priority"
        &xUserInputTask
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


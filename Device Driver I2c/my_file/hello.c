//PLATFORM BUS CODE OF me 
#include<linux/module.h>
#include<linux/gpio.h>
//for device register
#include<linux/of.h>
#include<linux/of_gpio.h>
//PLATFORM driver
#include<linux/platform_device.h>
//intrupt
#include<linux/interrupt.h> 

//DATA structure to be transmited in Intrupt of it 
struct data {
int led ;
int button ;
int intrupt 
};

//GPIO:
static int state;
//may hard code PIN VALUES too 

//ISR writting here :
static irqreturn_t isr(int irq , void *dev){

     struct data *d = dev;

     //get that state 
     state = gpio_get_value(d->led);
    //if intrup come change the state and send them to it :
    // state = !state;

    gpio_set_value( d->led , !state);
    //on succes it return 
    return IRQ_HANDLED;
}


//DEVICE
//start with IDS
 struct of_device_id gpioids[]={
    {.compatible = "mycompany,led-switch-gpio"},
    {}//empty
 };
MODULE_DEVICE_TABLE(of,gpioids); //added in into OF table 


//DRIVER


//driver fuctions:

int myprob(struct platform_device *pdev){


    //save device from interface : READ And WRITE:
    // interface

    struct device_node *np = pdev->dev.of_node; //node pointer saving deice -> dev -> of . node 

    //allocate all of them : 

    // struct data *d = pdev; 
    //gpio 

    //gpio valid

    // gpio_is_valid(d->led);//led/
    // gpio
    //  gpio_request();


    return 0;
}
int  myremove(struct platform_device *pdev){
 
    //free all the allocation

    // struct data *d = pdev;

    // free_irq(d->intrupt , d);
    //free both allocated GPIOS
    // gpio_free(d->led);
    // gpio_free(d->button);
    return 0;
}




//now register driver for it 
 struct platform_driver mygpiodriver ={
    .probe = myprob,
    .remove = myremove ,
    .driver ={
        .name ="gpiodriver",
        //table attach here 
        .of_match_table = gpioids
    }
 };

 //ALSO mentioned in BUS
 module_platform_driver(mygpiodriver); //mentiod driver into them 

static int __init start(void){

    return 0;
} 

static void __exit end(void){

}


//init 
module_init(start);
module_exit(end);

//baisc
MODULE_LICENSE("GPL");
MODULE_AUTHOR("MAAN__JAIN");
MODULE_DESCRIPTION("Now for exam");

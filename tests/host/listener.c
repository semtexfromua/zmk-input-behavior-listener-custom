/* The whole path of the ball as on the MK2 Mini: four listeners, arrows, scroll, acceleration, fed
 * with random motion while layers change in the middle of a report and the work queue is late. */
#include "stub.h"
int64_t now_ms=100000; bool layer_on=true; struct k_work_delayable*works[8]; int n_works; static int L=0; int cur_layer(void){return L;}
#include "move_to_keypress.inc"
#undef DT_DRV_COMPAT
#include "scroll_axis_lock.inc"
#undef DT_DRV_COMPAT
#include "listener.inc"
#undef zmk_keymap_layer_active
static int held[4],presses,late; static int mx,my,sh,sv,reports,empty; static long tx,ty,th,tv; static int wrong;
static int kp(struct zmk_behavior_binding*b,struct zmk_behavior_binding_event e){if(held[b->param1])wrong++;held[b->param1]++;presses++;return 0;}
static int kr(struct zmk_behavior_binding*b,struct zmk_behavior_binding_event e){if(!held[b->param1])wrong++;held[b->param1]--;return 0;}
static const struct behavior_driver_api kapi={kp,kr}; static const struct device kd={"kp",0,0,&kapi};
static struct behavior_move_to_keypress_data ad; static const struct behavior_move_to_keypress_config ac={.threshold=250,.x_threshold=200,.y_threshold=300,.rate_limit_ms=15,.reset_other_axis=true,.bindings={{"kp",0},{"kp",1},{"kp",2},{"kp",3}},.accel_count=3,.accel_points={500,60,3000,100,10000,250}};
static struct behavior_scroll_axis_lock_data sd; static const struct behavior_scroll_axis_lock_config sc={100,250};
static const struct behavior_driver_api aapi={move_to_keypress_keymap_binding_pressed}, sapi={scroll_axis_lock_binding_pressed};
static const struct device adev={"arrow",&ac,&ad,&aapi}, sdev={"scroll",&sc,&sd,&sapi}, ball={"ball"};
const struct device*zmk_behavior_get_binding(const char*n){return n[0]=='k'?&kd:n[0]=='a'?&adev:&sdev;}
static struct zmk_pointing_resolution_multipliers mult={15,15}; struct zmk_pointing_resolution_multipliers zmk_pointing_resolution_multipliers_get_current_profile(void){return mult;}
void zmk_hid_mouse_scroll_set(int16_t h,int16_t v){sh=h;sv=v;} void zmk_hid_mouse_movement_set(int16_t x,int16_t y){mx=x;my=y;} int zmk_hid_mouse_button_press(int b){return 0;} int zmk_hid_mouse_button_release(int b){return 0;}
int zmk_endpoints_send_mouse_report(void){reports++;empty+=!mx&&!my&&!sh&&!sv;tx+=mx;ty+=my;th+=sh;tv+=sv;if((mx||my)&&(L==1||L==2||L==4))wrong++;if((sh||sv)&&L!=1)wrong++;if(sh&&sv)wrong++;return 0;}
int behavior_sensor_keymap_binding_accept_data(struct zmk_behavior_binding*b,struct zmk_behavior_binding_event e,const struct zmk_sensor_config*c,size_t s,const struct zmk_sensor_channel_data*d){return 0;}
int behavior_sensor_keymap_binding_process(struct zmk_behavior_binding*b,struct zmk_behavior_binding_event e,enum behavior_sensor_binding_process_mode m){return 1;}
#define CURVE .accel_cos=POINTER_ACCEL_ONE,.accel_sin=0,.accel_count=5,.accel_points={1000,50,5000,100,15000,100,30000,150,43000,400}
static struct input_behavior_listener_config
 cbase={.scale_multiplier=1,.scale_divisor=6,.evt_type=2,.x_input_code=0,.y_input_code=1,.layers_count=2,.layers={0,5},CURVE},
 cetc={.scale_multiplier=1,.scale_divisor=6,.evt_type=2,.x_input_code=0,.y_input_code=1,.layers_count=1,.layers={3},CURVE};
static struct {struct input_behavior_listener_config c; struct zmk_behavior_binding b[1];} cscr={{.scale_multiplier=1,.scale_divisor=1,.evt_type=2,.x_input_code=6,.y_input_code=8,.layers_count=1,.layers={1},.bindings_count=1},{{"scroll"}}}, carr={{.scale_multiplier=1,.scale_divisor=1,.evt_type=2,.x_input_code=0,.y_input_code=1,.layers_count=1,.layers={2},.bindings_count=1},{{"arrow"}}};
static struct input_behavior_listener_data d0,d1,d2,d3;
static void ev(int code,int v,int sync){struct input_event e={.dev=&ball,.sync=sync,.type=2,.code=code,.value=v};input_behavior_handler(&cbase,&d0,&e);input_behavior_handler(&cetc,&d1,&e);input_behavior_handler(&cscr.c,&d2,&e);input_behavior_handler(&carr.c,&d3,&e);}
static void roll(int x,int y){if(x)ev(0,x,!y);if(y)ev(1,y,1);}
static void run(int ms){while(ms--){now_ms++;for(int i=0;i<n_works;i++)if(works[i]->on&&now_ms>=works[i]->due+late){works[i]->on=false;works[i]->fn(&works[i]->work);}}}
static unsigned r=1; static int rnd(int n){r=r*1103515245u+12345u;return (r>>16)%n;}
static void setl(int l){L=l;layer_on=(l==2);}
int main(void){
 input_behavior_move_to_keypress_init(&adev);input_behavior_scroll_axis_lock_init(&sdev);
 long stuck=0,N=300000;
 for(long k=0;k<N;k++){ if(!rnd(40))setl(rnd(6)); if(!rnd(200)){late=rnd(25);mult.wheel=mult.hor_wheel=rnd(2)*15;} int f=rnd(4)==0?2047:rnd(3)==0?300:20; int x=rnd(2*f+1)-f,y=rnd(2*f+1)-f;
   if(!rnd(50)&&x){ev(0,x,0);setl(rnd(6));if(y)ev(1,y,1);} else roll(x,y); run(rnd(30)==0?rnd(400):1+rnd(16));
   if(k%1000==0){setl(rnd(6));run(60);stuck+=held[0]||held[1]||held[2]||held[3];} }
 int bad=wrong||stuck||!presses||!th||!tv; printf("%s listener: %ld random reports: %d wrong, %ld times a key stayed pressed\n",bad?"FAIL ":"ok   ",N,wrong,stuck);
 int sp[]={1,2,4,10,40,120,344};
 for(int i=0;i<7;i++){setl(0);run(5000);reports=empty=tx=ty=0;for(int k=0;k<1250;k++){roll(sp[i],0);run(8);}int e=empty>0||!tx; bad+=e; printf("%s listener: %d counts a report: %d of %d reports are empty\n",e?"FAIL ":"ok   ",sp[i],empty,reports);}
 return bad!=0;
}

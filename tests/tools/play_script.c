/* Plays a list of button presses in any libretro core and prints speed plus picture and sound fingerprints.
 * Build: cc -I CORE/include -o play_script play_script.c -ldl
 * Use:   play_script core.so game.nes "60 8:S 200 40:R 20:RA!" out/   (frames:buttons, ! saves a picture) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <dlfcn.h>
#include <time.h>
#include "libretro.h"
static unsigned char b[16]; static uint64_t vh=1469598103934665603ull, ah=1469598103934665603ull; static uint32_t fb[256*400]; static unsigned W,H; static long loud; static long naud;
static uint64_t mix(uint64_t h,const void*p,size_t n){const unsigned char*c=p;while(n--){h^=*c++;h*=1099511628211ull;}return h;}
static bool env(unsigned c,void*d){(void)d;return c==RETRO_ENVIRONMENT_SET_PIXEL_FORMAT;}
static void vid(const void*d,unsigned w,unsigned h,size_t p){W=w;H=h;for(unsigned y=0;y<h;y++)memcpy(fb+y*w,(const char*)d+y*p,w*4);vh=mix(vh,fb,w*h*4);}
static void as(int16_t l,int16_t r){(void)l;(void)r;} static size_t ab(const int16_t*d,size_t f){ah=mix(ah,d,f*4);naud+=f;for(size_t i=0;i<f*2;i++)if(abs(d[i])>loud)loud=abs(d[i]);return f;}
static void ip(void){} static int16_t is(unsigned p,unsigned d,unsigned i,unsigned id){(void)d;(void)i;return p==0&&id<16?b[id]:0;}
int main(int c,char**v){ /* so rom script outprefix ; script: frames:buttons[!] */
 void*h=dlopen(v[1],RTLD_NOW); if(!h){puts(dlerror());return 1;}
 #define S(n) __typeof__(&n) p_##n=dlsym(h,#n)
 S(retro_set_environment);S(retro_set_video_refresh);S(retro_set_audio_sample);S(retro_set_audio_sample_batch);S(retro_set_input_poll);S(retro_set_input_state);S(retro_init);S(retro_load_game);S(retro_run);S(retro_get_system_av_info);S(retro_unload_game);S(retro_deinit);
 p_retro_set_environment(env);p_retro_init();p_retro_set_video_refresh(vid);p_retro_set_audio_sample(as);p_retro_set_audio_sample_batch(ab);p_retro_set_input_poll(ip);p_retro_set_input_state(is);
 FILE*f=fopen(v[2],"rb");fseek(f,0,2);long z=ftell(f);rewind(f);void*r=malloc(z);if(fread(r,1,z,f)!=(size_t)z)return 1;struct retro_game_info g={0};g.path=v[2];g.data=r;g.size=z;
 if(!p_retro_load_game(&g)){puts("load failed");return 1;} struct retro_system_av_info a;p_retro_get_system_av_info(&a);printf("%ux%u aspect %.4f fps %.4f\n",a.geometry.base_width,a.geometry.base_height,a.geometry.aspect_ratio,a.timing.fps);
 char*s=strdup(v[3]);long n=0;struct timespec t0,t1;clock_gettime(CLOCK_MONOTONIC,&t0);
 for(char*q=strtok(s," ");q;q=strtok(0," ")){int k=atoi(q);char*o=strchr(q,':');memset(b,0,16);int shot=strchr(q,'!')!=0; if(o)for(o++;*o;o++)switch(*o){case'A':b[8]=1;break;case'B':b[0]=1;break;case'S':b[3]=1;break;case'E':b[2]=1;break;case'U':b[4]=1;break;case'D':b[5]=1;break;case'L':b[6]=1;break;case'R':b[7]=1;}
  while(k--){p_retro_run();n++;} if(shot){char m[300];snprintf(m,300,"%s%05ld.ppm",v[4],n);FILE*w=fopen(m,"wb");fprintf(w,"P6\n%u %u\n255\n",W,H);for(unsigned i=0;i<W*H;i++){fputc(fb[i]>>16&255,w);fputc(fb[i]>>8&255,w);fputc(fb[i]&255,w);}fclose(w);}}
 clock_gettime(CLOCK_MONOTONIC,&t1);double e=t1.tv_sec-t0.tv_sec+(t1.tv_nsec-t0.tv_nsec)/1e9;printf("frames %ld  %.2f ms/frame  video %016llx audio %016llx peak %ld samples/frame %ld\n",n,e*1000/n,(unsigned long long)vh,(unsigned long long)ah,loud,naud/n);
 p_retro_unload_game();p_retro_deinit();return 0;}

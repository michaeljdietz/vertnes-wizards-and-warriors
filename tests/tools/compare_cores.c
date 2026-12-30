/* Runs one fixed button script in any libretro core (this one, Nestopia ...) and saves pictures and memory lines to compare.
 * Build: cc -DDEV=1 -I CORE/include -o compare_cores compare_cores.c -ldl
 * Use:   compare_cores core.so game.nes 3000 out/prefix- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <stdarg.h>
#include "libretro.h"
static unsigned char b[16];static int pf=0;static unsigned W,H;static unsigned fb[1024*1024];
static bool env(unsigned c,void*d){if(c==RETRO_ENVIRONMENT_SET_PIXEL_FORMAT){pf=*(int*)d;return true;}if(c==9||c==31){*(const char**)d="/tmp";return true;}return false;}
static void vid(const void*d,unsigned w,unsigned h,size_t p){if(!d)return;W=w;H=h;for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){const char*r=(const char*)d+y*p;if(pf==1)fb[y*w+x]=((unsigned*)r)[x];else{unsigned v=((unsigned short*)r)[x];fb[y*w+x]=(v>>11&31)<<19|(v>>5&63)<<10|(v&31)<<3;}}}
static void as(int16_t l,int16_t r){(void)l;(void)r;}static size_t ab(const int16_t*d,size_t f){(void)d;return f;}static void ip(void){}
static int16_t is(unsigned p,unsigned d,unsigned i,unsigned id){(void)i;if(p||(d&255)!=1)return 0;if(id==256){int m=0;for(int k=0;k<16;k++)m|=b[k]<<k;return m;}return id<16?b[id]:0;}
int main(int c,char**v){void*h=dlopen(v[1],RTLD_NOW);if(!h){puts(dlerror());return 1;}
#define S(n) __typeof__(&n) p_##n=dlsym(h,#n)
S(retro_set_environment);S(retro_set_video_refresh);S(retro_set_audio_sample);S(retro_set_audio_sample_batch);S(retro_set_input_poll);S(retro_set_input_state);S(retro_init);S(retro_load_game);S(retro_run);S(retro_get_memory_data);
p_retro_set_environment(env);p_retro_set_video_refresh(vid);p_retro_set_audio_sample(as);p_retro_set_audio_sample_batch(ab);p_retro_set_input_poll(ip);p_retro_set_input_state(is);p_retro_init();
FILE*f=fopen(v[2],"rb");static char r[400000];size_t z=fread(r,1,sizeof r,f);struct retro_game_info g={0};g.path=v[2];g.data=r;g.size=z;if(!p_retro_load_game(&g)){puts("loadfail");return 1;}
void(*sp)(unsigned,unsigned)=dlsym(h,"retro_set_controller_port_device");sp(0,DEV);sp(1,DEV);int N=atoi(v[3]);unsigned char*m=0;for(int i=0;i<N;i++){memset(b,0,16);if(i>200&&i<900&&i%128<8)b[3]=1;if(i>=900){b[7]=1;if(i%50<22)b[8]=1;if(i%60<6)b[4]=1;}p_retro_run();m=p_retro_get_memory_data(2);if((i>=900&&i%200==0)||i==N-1){printf("%5d room %02X cam %d,%d |",i,m[0x65D],m[0x49]|m[0x4A]<<8,m[0x4B]|m[0x4C]<<8);for(int k=0x40;k<0x54;k++)printf(" %02X",m[k]);puts("");char n[200];snprintf(n,200,"%s%05d.ppm",v[4],i);FILE*w=fopen(n,"wb");fprintf(w,"P6\n%u %u\n255\n",W,H);for(unsigned q=0;q<W*H;q++){fputc(fb[q]>>16&255,w);fputc(fb[q]>>8&255,w);fputc(fb[q]&255,w);}fclose(w);}}return 0;}

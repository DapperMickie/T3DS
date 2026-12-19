/* Synthetic RGB565 sample in the same orientation as the top LCD. */
static void previewFixture(void){
    int w=preview.device?112:400,h=preview.device?240:224;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        u16 color=0x1084;
        if(y<20)color=0x2127;
        if(y>=8&&y<12&&x>=9&&x<70)color=0x9cff;
        if(y>30&&y<91&&x>=8&&x<w-8){
            color=0x2890+((x*14/w)<<11)+((90-y)/3<<5);
            if(x<40&&y>65&&y<69)color=0xffff;
        }
        if(y>=102&&x>=8&&x<w-8){
            int col=(x-8)%(preview.device?104:130),row=(y-102)%34;
            if(col<19&&row<19)color=0x4db8;
            else if(col>=25&&col<84&&row<5)color=0xe73c;
            else if(col>=25&&col<64&&row>=11&&row<14)color=0x8410;
        }
        preview.pixels[(x+(400-w)/2)*240+239-y-(240-h)/2]=color;
    }
    preview.ready=true;
}

/* Center icons at (cx,cy). Keep both raster sizes at their native resolution. */
#include "assets/icons.inc"
static void icon(PrintConsole *c,int cx,int cy,int id,int px,u16 color){
    if(id<0||id>=IC_COUNT||(px!=16&&px!=20))return;
    const u8 *mask=t3dsAtlas+atlas32(12)+id*(16*16+20*20)+(px==20?16*16:0);
    for(int y=0;y<px;y++)for(int x=0;x<px;x++)
        blend(c,cx-px/2+x,cy-px/2+y,color,*mask++);
}
static void drawEmoji(PrintConsole *c,int x,int y,int index,int size){
    int side=fontPx[size];
    const u8 *p=t3dsAtlas+atlas32(8)+index*512;
    for(int j=0;j<side;j++){
        int sy=(2*j+1)*8/side;
        for(int i=0;i<side;i++){
            int sx=(2*i+1)*8/side;
            unsigned v=atlas16(p+2*(16*sy+sx));
            if(v&15)blend(c,x+i,y+j,RGB((v>>12)*17,(v>>8&15)*17,(v>>4&15)*17),(v&15)*17);
        }
    }
}

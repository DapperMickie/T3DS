/* Four-module white quiet zone at integral scale. For dense links the
   domain stays on the touchscreen and the code takes the entire top LCD. */
static void displayCode(Page *p){
    int n=qrcodegen_getSize(qrPixels);
    if(n<21||n>177)return;
    int scale=240/(n+8),side=scale*(n+8);
    int left=(400-side)/2,topY=(240-side)/2;
    box(&top,left,topY,side,side,0,0xffff);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(qrcodegen_getModule(qrPixels,x,y))
        box(&top,left+(x+4)*scale,topY+(y+4)*scale,scale,scale,0,0);
    if(side<168&&*str(p->args,"code"))
        centered(&top,5,205,390,30,str(p->args,"code"),LARGE,INK);
}

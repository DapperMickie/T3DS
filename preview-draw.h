/* Include after text() and the color definitions. Draw last on the top LCD. */
static void previewDraw(void){
    if(!preview.active)return;
    if(preview.ready){
        memcpy(top.frameBuffer,preview.pixels,sizeof preview.pixels);
        return;
    }
    box(&top,0,0,400,240,0,BG);
    text(&top,18,93,preview.device?"Device screenshot":"Browser preview",LARGE,INK,364);
    text(&top,18,125,preview.error?preview.error:"Waiting for first frame...",BODY,
         preview.error?AMBER:SOFT,364);
}

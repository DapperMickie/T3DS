/* Synthetic SD entries only. Never inspect a simulator user's filesystem. */
static const char attachmentSample[]="Example notes from the simulator.\n";
static const unsigned char attachmentPixel[]={
    71,73,70,56,57,97,1,0,1,0,128,0,0,0,0,0,255,255,255,
    44,0,0,0,0,1,0,1,0,0,2,2,68,1,0,59
};
static json_t *attachmentScan(void){
    json_t *list=json_array();
    json_array_append_new(list,attachmentItem("notes.txt",sizeof attachmentSample-1));
    json_array_append_new(list,attachmentItem("pixel.gif",sizeof attachmentPixel));
    return list;
}
static bool attachmentFixtureValid(json_t *it){
    size_t n=NUM(it,"sizeBytes");
    if(GET(it,"photo"))return n==3&&!strcmp(str(it,"photo"),"/9j/");
    if(GET(it,"contents"))return json_string_length(GET(it,"contents"))==n;
    return (!strcmp(str(it,"name"),"notes.txt")&&n==sizeof attachmentSample-1)||
           (!strcmp(str(it,"name"),"pixel.gif")&&n==sizeof attachmentPixel);
}

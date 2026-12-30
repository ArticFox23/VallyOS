#include <assert.h>
#include <string.h>
#include "../kernel/web.c"

int main(void){
    const char *html="<html><style>body{color:red}</style><script>hidden()</script>"
        "<h1>Results</h1><a class='result' href='https://example.org/page'>Example</a>"
        "<p>Visible &amp; readable</p></html>";
    html_to_text((const unsigned char *)html,(vally_u32)strlen(html),"https://example.org/");
    assert(strstr(page_text,"Results")&&strstr(page_text,"Visible & readable"));
    assert(!strstr(page_text,"hidden")&&!strstr(page_text,"color"));
    assert(link_count==1&&!strcmp(links[0],"https://example.org/page"));
    char url[256];
    assert(resolve_link("https://lite.duckduckgo.com/lite/","//duckduckgo.com/l/?uddg=https%3A%2F%2Fexample.org%2Fa&x=1",url,sizeof(url)));
    assert(!strcmp(url,"https://example.org/a"));
    assert(!resolve_link("https://example.org/","javascript:alert(1)",url,sizeof(url)));
    return 0;
}

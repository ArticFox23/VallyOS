#include <assert.h>
#include <string.h>
#include "../kernel/web.c"

int main(void){
    assert(web_is_iso_url("https://example.org/image.ISO?download=1"));
    assert(!web_is_iso_url("https://example.org/image.iso.html"));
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
    assert(resolve_link("https://example.org/path/page?old=1","?new=2",url,sizeof(url)));
    assert(!strcmp(url,"https://example.org/path/page?new=2"));
    html="<script>if (a < b) { x = '<div>'; }</script><a href='/page?a=1&amp;b=2'>Next page</a>";
    html_to_text((const unsigned char *)html,(vally_u32)strlen(html),"https://example.org/");
    assert(strstr(page_text,"Next page")&&!strstr(page_text,"div"));
    assert(link_count==1&&!strcmp(links[0],"https://example.org/page?a=1&b=2"));
    assert(web_link_at_offset((vally_u32)(strstr(page_text,"Next page")-page_text))==links[0]);
    copy_string(status_text,"DNS LOOKUP FAILED",sizeof(status_text));show_load_error();
    assert(!link_count&&strstr(page_text,"DNS LOOKUP FAILED")&&!strstr(page_text,"Next page"));
    return 0;
}

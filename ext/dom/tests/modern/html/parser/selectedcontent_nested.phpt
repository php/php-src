--TEST--
Dom\HTMLDocument: nested <selectedcontent> elements do not grow the tree exponentially
--EXTENSIONS--
dom
--FILE--
<?php

function parse(string $html): string {
    return Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR | LIBXML_HTML_NOIMPLIED)->saveHtml();
}

echo parse('<select><selectedcontent></selectedcontent><option>a</option><option selected><b>b</b></option></select>'), "\n";

$level = '<select><selectedcontent></selectedcontent><option selected><marquee>';

echo parse(str_repeat($level, 2) . 'x'), "\n";

$dom = Dom\HTMLDocument::createFromString(str_repeat($level, 12) . 'x', LIBXML_NOERROR);
var_dump($dom->getElementsByTagName('select')->length);

?>
--EXPECT--
<select><selectedcontent><b>b</b></selectedcontent><option>a</option><option selected=""><b>b</b></option></select>
<select><selectedcontent><marquee><select><selectedcontent></selectedcontent><option selected=""><marquee>x</marquee></option></select></marquee></selectedcontent><option selected=""><marquee><select><selectedcontent></selectedcontent><option selected=""><marquee>x</marquee></option></select></marquee></option></select>
int(23)

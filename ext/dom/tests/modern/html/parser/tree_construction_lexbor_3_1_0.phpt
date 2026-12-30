--TEST--
Dom\HTMLDocument: tree construction cases fixed in Lexbor 3.1.0
--EXTENSIONS--
dom
--FILE--
<?php

function document(string $name, string $html): void {
    echo $name, ': ', Dom\HTMLDocument::createFromString("<!DOCTYPE html>$html", LIBXML_NOERROR)->saveHtml(), "\n";
}

document('duplicate xmlns', '<svg xmlns="a" xmlns="b"></svg>');
document('text after </html> in a frameset', '<frameset></frameset></html>x y');
document('whitespace in a template column group', '<template><col>a </template>');
document('table text in a template', '<template><tr><i></tr> </template>');
document('adoption agency', '<b><s><div><u><x><y><z><div></b>x');

$dom = Dom\HTMLDocument::createEmpty();
$dom->append($path = $dom->createElementNS('http://www.w3.org/2000/svg', 'path'));
$path->innerHTML = '<p><b></p></b><span>';
echo 'end tag in a foreign fragment: ', $path->innerHTML, "\n";

?>
--EXPECT--
duplicate xmlns: <!DOCTYPE html><html><head></head><body><svg xmlns="a"></svg></body></html>
text after </html> in a frameset: <!DOCTYPE html><html><head></head><frameset></frameset> </html>
whitespace in a template column group: <!DOCTYPE html><html><head><template><col> </template></head><body></body></html>
table text in a template: <!DOCTYPE html><html><head><template><tr></tr><i></i> </template></head><body></body></html>
adoption agency: <!DOCTYPE html><html><head></head><body><b><s></s></b><s><div><b><u><x><y><z></z></y></x></u></b><div><b></b>x</div></div></s></body></html>
end tag in a foreign fragment: <p><b></b></p><b><span></span></b>

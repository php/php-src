--TEST--
xml_parse_into_struct() closing elements opened by a previous xml_parse() call
--EXTENSIONS--
xml
--FILE--
<?php

$parser = xml_parser_create();
xml_parse($parser, '<a><b>', false);
var_dump(xml_parse_into_struct($parser, '</b><c>text</c></a>', $values));
foreach ($values as $value) {
    echo $value['tag'], ' ', $value['type'], ' ', $value['level'], PHP_EOL;
}

$parser = xml_parser_create();
xml_set_element_handler($parser, function () {
    throw new Exception('start');
}, function () {});
try {
    xml_parse($parser, '<a><b>', false);
} catch (Exception $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}
var_dump(xml_parse_into_struct($parser, '</b></a>', $values));

?>
--EXPECT--
int(1)
B close 0
C complete 1
A close 0
Exception: start
int(1)

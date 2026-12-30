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

?>
--EXPECT--
int(1)
C complete 1

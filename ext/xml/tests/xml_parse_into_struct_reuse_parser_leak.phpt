--TEST--
xml_parse_into_struct(): tag names left open by a first call are freed when the parser is reused
--EXTENSIONS--
xml
--FILE--
<?php

$parser = xml_parser_create();
var_dump(xml_parse_into_struct($parser, '<root><child>', $values));
var_dump(xml_parse_into_struct($parser, '', $values));
echo "Done\n";

?>
--EXPECT--
int(0)
int(0)
Done

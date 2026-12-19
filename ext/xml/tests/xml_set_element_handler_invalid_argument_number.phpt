--TEST--
xml_set_element_handler(): invalid end handler is blamed on argument #3 and null start handler raises no deprecation
--EXTENSIONS--
xml
--FILE--
<?php

class Handler
{
    public function start($parser, $name, $attrs)
    {
    }

    public function end($parser, $name)
    {
    }
}

$handler = new Handler();

try {
    xml_set_element_handler(xml_parser_create(), [$handler, 'start'], [$handler, 'nonexistent']);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    xml_set_element_handler(xml_parser_create(), fn($parser, $name, $attrs) => null, []);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    xml_set_element_handler(xml_parser_create(), null, []);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
TypeError: xml_set_element_handler(): Argument #3 ($end_handler) must be of type callable|string|null
TypeError: xml_set_element_handler(): Argument #3 ($end_handler) must be of type callable|string|null
TypeError: xml_set_element_handler(): Argument #3 ($end_handler) must be of type callable|string|null

--TEST--
CSS Selectors - Destroying a deeply nested selector does not overflow the stack
--EXTENSIONS--
dom
--INI--
memory_limit=-1
--FILE--
<?php

$dom = Dom\HTMLDocument::createFromString('<!DOCTYPE html><p>x</p>');

function nest(string $function, string $inner): string {
    return str_repeat("$function(", 150000) . $inner . str_repeat(')', 150000);
}

$selectors = [
    'invalid :is()' => nest(':is', 'p') . ', !',
    'invalid :not()' => nest(':not', 'p') . ', !',
    'invalid :nth-child(of)' => str_repeat(':nth-child(1 of ', 150000) . 'p' . str_repeat(')', 150000) . ', !',
    'dropped from a forgiving list' => ':is(' . nest(':is', 'p') . ' !, p)',
];

foreach ($selectors as $name => $selector) {
    echo $name, ': ';
    try {
        echo $dom->querySelector($selector)->localName, "\n";
    } catch (DOMException $e) {
        echo $e->getMessage(), "\n";
    }
}

?>
--EXPECT--
invalid :is(): Invalid selector (Selectors. Unexpected token: !)
invalid :not(): Invalid selector (Selectors. Unexpected token: !)
invalid :nth-child(of): Invalid selector (Selectors. Unexpected token: !)
dropped from a forgiving list: p

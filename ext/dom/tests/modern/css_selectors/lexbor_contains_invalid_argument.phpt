--TEST--
CSS Selectors - Pseudo classes: :lexbor-contains() with an invalid argument
--EXTENSIONS--
dom
--FILE--
<?php

$dom = Dom\HTMLDocument::createFromString('<p><a>needle</a></p>', LIBXML_NOERROR);

foreach ([':lexbor-contains(1):is(a)', ':is(:lexbor-contains(1), a)'] as $selector) {
    try {
        var_dump($dom->querySelectorAll($selector)->length);
    } catch (DOMException $e) {
        echo $e->getMessage(), "\n";
    }
}

?>
--EXPECT--
Invalid selector (Selectors. Unexpected token: 1)
int(1)

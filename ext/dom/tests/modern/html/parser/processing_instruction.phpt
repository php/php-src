--TEST--
Dom\HTMLDocument parses processing instructions between text nodes
--EXTENSIONS--
dom
--FILE--
<?php

function dump(Dom\Node $parent): void {
    foreach ($parent->childNodes as $node) {
        echo get_class($node), " ", json_encode($node instanceof Dom\ProcessingInstruction ? [$node->target, $node->data] : $node->textContent), "\n";
    }
}

foreach (['a<?b>c', 'x<?php echo 1; ?>y', '<?xml version="1.0"?>', '<?>'] as $html) {
    $dom = Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR | LIBXML_HTML_NOIMPLIED);
    echo json_encode($html), "\n";
    dump($dom);
    echo $dom->saveHtml(), "\n\n";
}

$dom = Dom\HTMLDocument::createFromString('<div></div>', LIBXML_NOERROR);
$div = $dom->body->firstChild;
$div->innerHTML = 'a<?b>c';
dump($div);
echo $div->innerHTML, "\n";

?>
--EXPECT--
"a<?b>c"
Dom\Text "a"
Dom\ProcessingInstruction ["b",""]
Dom\Text "c"
a<?b >c

"x<?php echo 1; ?>y"
Dom\Text "x"
Dom\ProcessingInstruction ["php","echo 1; "]
Dom\Text "y"
x<?php echo 1; >y

"<?xml version=\"1.0\"?>"
Dom\Comment "?xml version=\"1.0\"?"
<!--?xml version="1.0"?-->

"<?>"
Dom\Comment "?"
<!--?-->

Dom\Text "a"
Dom\ProcessingInstruction ["b",""]
Dom\Text "c"
a<?b >c

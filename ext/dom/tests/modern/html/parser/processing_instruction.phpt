--TEST--
Dom\HTMLDocument parses processing instructions as bogus comments
--EXTENSIONS--
dom
--FILE--
<?php

function dump(Dom\Node $parent): void {
    foreach ($parent->childNodes as $node) {
        echo get_class($node), " ", json_encode($node->textContent), "\n";
    }
}

foreach (['a<?b>c', "x<?php echo 1; ?>y", 'x<?b  c?>y', '<?xml version="1.0"?>', '<?>'] as $html) {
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

Dom\HTMLDocument::createFromString('a<?b>c', LIBXML_HTML_NOIMPLIED);

?>
--EXPECTF--
"a<?b>c"
Dom\Text "a"
Dom\Comment "?b"
Dom\Text "c"
a<!--?b-->c

"x<?php echo 1; ?>y"
Dom\Text "x"
Dom\Comment "?php echo 1; ?"
Dom\Text "y"
x<!--?php echo 1; ?-->y

"x<?b  c?>y"
Dom\Text "x"
Dom\Comment "?b  c?"
Dom\Text "y"
x<!--?b  c?-->y

"<?xml version=\"1.0\"?>"
Dom\Comment "?xml version=\"1.0\"?"
<!--?xml version="1.0"?-->

"<?>"
Dom\Comment "?"
<!--?-->

Dom\Text "a"
Dom\Comment "?b"
Dom\Text "c"
a<!--?b-->c

Warning: Dom\HTMLDocument::createFromString(): tokenizer error unexpected-question-mark-instead-of-tag-name in Entity, line: 1, column: 3 in %s on line %d

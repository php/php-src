--TEST--
DOMNodeList item access and iteration over a child node that cannot be wrapped
--EXTENSIONS--
dom
--FILE--
<?php

$xml = '<!DOCTYPE r [<!ELEMENT r EMPTY><!ATTLIST r a CDATA "x"><!ENTITY e "v">]><r/>';

function dump(callable $fn): void
{
    try {
        $node = $fn();
        var_dump($node === null ? null : $node::class);
    } catch (\Throwable $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }
}

foreach (['DOMDocument' => DOMDocument::class, 'Dom\XMLDocument' => Dom\XMLDocument::class] as $label => $class) {
    if ($class === DOMDocument::class) {
        $doc = new DOMDocument;
        $doc->loadXML($xml);
    } else {
        $doc = Dom\XMLDocument::createFromString($xml);
    }
    $list = $doc->doctype->childNodes;

    echo "--- $label: item() ---\n";
    var_dump($list->length);
    for ($i = 0; $i < $list->length; $i++) {
        dump(fn() => $list->item($i));
    }
    dump(fn() => $list->item(1));
    dump(fn() => $list->item(2));
    dump(fn() => $list->item(0));

    echo "--- $label: dimension read ---\n";
    $list = $doc->doctype->childNodes;
    for ($i = 0; $i < $list->length; $i++) {
        dump(fn() => $list[$i]);
    }

    echo "--- $label: foreach ---\n";
    try {
        foreach ($list as $key => $node) {
            var_dump($key, $node::class);
        }
    } catch (\Throwable $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }

    echo "--- $label: getIterator() ---\n";
    $it = $list->getIterator();
    var_dump($it->valid(), $it->key(), $it->current()::class);
    try {
        $it->next();
    } catch (\Throwable $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }
    var_dump($it->valid(), $it->current());
    $it->next();
    var_dump($it->valid(), $it->current());
}

echo "--- unwrappable node first ---\n";
$doc = new DOMDocument;
$doc->loadXML('<!DOCTYPE r [<!ATTLIST r a CDATA "x"><!ENTITY e "v">]><r/>');
$list = $doc->doctype->childNodes;
try {
    foreach ($list as $node) {
        var_dump($node::class);
    }
} catch (\Throwable $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
try {
    $list->getIterator();
} catch (\Throwable $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
dump(fn() => $list->item(0));
dump(fn() => $list->item(1));

?>
--EXPECT--
--- DOMDocument: item() ---
int(3)
string(9) "DOMEntity"
Error: Unsupported node type: 16
string(9) "DOMEntity"
Error: Unsupported node type: 16
string(9) "DOMEntity"
string(9) "DOMEntity"
--- DOMDocument: dimension read ---
string(9) "DOMEntity"
Error: Unsupported node type: 16
string(9) "DOMEntity"
--- DOMDocument: foreach ---
int(0)
string(9) "DOMEntity"
Error: Unsupported node type: 16
--- DOMDocument: getIterator() ---
bool(true)
int(0)
string(9) "DOMEntity"
Error: Unsupported node type: 16
bool(false)
NULL
bool(false)
NULL
--- Dom\XMLDocument: item() ---
int(3)
string(10) "Dom\Entity"
Error: Unsupported node type: 16
string(10) "Dom\Entity"
Error: Unsupported node type: 16
string(10) "Dom\Entity"
string(10) "Dom\Entity"
--- Dom\XMLDocument: dimension read ---
string(10) "Dom\Entity"
Error: Unsupported node type: 16
string(10) "Dom\Entity"
--- Dom\XMLDocument: foreach ---
int(0)
string(10) "Dom\Entity"
Error: Unsupported node type: 16
--- Dom\XMLDocument: getIterator() ---
bool(true)
int(0)
string(10) "Dom\Entity"
Error: Unsupported node type: 16
bool(false)
NULL
bool(false)
NULL
--- unwrappable node first ---
Error: Unsupported node type: 16
Error: Unsupported node type: 16
Error: Unsupported node type: 16
string(9) "DOMEntity"

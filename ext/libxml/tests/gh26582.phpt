--TEST--
GH-26582 (Use-after-free of the context set by libxml_set_streams_context())
--EXTENSIONS--
libxml
simplexml
--FILE--
<?php
echo "Released context replaced\n";
$ctx = stream_context_create();
libxml_set_streams_context($ctx);
$ctx = null;
libxml_set_streams_context(stream_context_create());

$file = __DIR__ . '/gh26582.xml';
file_put_contents($file, '<root/>');

echo "Temporary context\n";
libxml_set_streams_context(stream_context_create());
var_dump(simplexml_load_file($file)->getName());

echo "Same context set twice\n";
$a = stream_context_create(['http' => ['method' => 'POST']]);
libxml_set_streams_context($a);
libxml_set_streams_context($a);
var_dump(simplexml_load_file($file)->getName());

echo "Replaced context still usable\n";
libxml_set_streams_context(stream_context_create());
var_dump(stream_context_get_options($a)['http']['method']);

echo "Default context replaced\n";
unset($a);
libxml_set_streams_context(stream_context_get_default());
libxml_set_streams_context(stream_context_create());
libxml_set_streams_context(stream_context_get_default());
var_dump(simplexml_load_file($file)->getName());
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26582.xml');
?>
--EXPECT--
Released context replaced
Temporary context
string(4) "root"
Same context set twice
string(4) "root"
Replaced context still usable
string(4) "POST"
Default context replaced
string(4) "root"

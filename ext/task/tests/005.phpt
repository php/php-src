--TEST--
TaskManager workers receive integers, strings, and arrays
--EXTENSIONS--
task
--FILE--
<?php
$manager = new TaskManager(1);
$manager->addFunction(function (mixed $data): void {
    echo json_encode($data, JSON_THROW_ON_ERROR), "\n";
});
var_dump($manager->start());
var_dump($manager->run(1));
var_dump($manager->run("hello"));
var_dump($manager->run(["id" => 42, "tags" => ["a", "b"]]));
var_dump($manager->shutdown());
?>
--EXPECTREGEX--
(?s)\A.*bool\(true\).*bool\(true\).*bool\(true\).*bool\(true\).*1\n"hello"\n\{"id":42,"tags":\["a","b"\]\}\n.*bool\(true\).*\z

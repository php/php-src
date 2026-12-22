--TEST--
TaskManager workers invoke the registered handler
--EXTENSIONS--
task
--FILE--
<?php
$manager = new TaskManager(1);
$manager->addFunction(function (int $data): void {
    echo "handled $data\n";
});
var_dump($manager->start());
var_dump($manager->run(1));
var_dump($manager->run(2));
var_dump($manager->shutdown());
?>
--EXPECTREGEX--
(?s)\A.*bool\(true\).*bool\(true\).*bool\(true\).*handled 1\nhandled 2\n.*bool\(true\).*\z

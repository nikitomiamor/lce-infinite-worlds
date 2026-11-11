use strict;
use warnings;
use File::Find;

my $root = shift or die "usage: patch_reset_end_as.pl <scripts dir>\n";
my ($menu, $world);
find(sub {
    $menu = $File::Find::name if $_ eq 'LaunchMoreOptionsMenu.as';
    $world = $File::Find::name if /^WorldOptions_\d+\.as$/;
}, $root);
die "LaunchMoreOptionsMenu.as not found\n" unless $menu;
die "WorldOptions_N.as not found\n" unless $world;

sub slurp { local $/; open my $f, '<', $_[0] or die "$_[0]: $!"; my $s = <$f>; close $f; $s }
sub spit { open my $f, '>', $_[0] or die "$_[0]: $!"; print $f $_[1]; close $f }

my $m = slurp($menu);
die "menu already patched\n" if $m =~ /CheckboxResetEnd/;
my $n = 0;

$n += $m =~ s/(\n(\s*)WorldOptions\.CheckboxResetNether\.visible = WorldOptions\.CheckboxResetNether\.parent && WorldOptions\.visible;)/$1\n$2if(WorldOptions.CheckboxResetEnd)\n$2\{\n$2   WorldOptions.CheckboxResetEnd.visible = WorldOptions.CheckboxResetEnd.parent && WorldOptions.visible;\n$2\}/;

$n += $m =~ s/(\n(\s*)if\(WorldOptions\.CheckboxResetNether\)\s*\n\s*\{\s*\n\s*WorldOptions\.CheckboxResetNether\.visible = false;\s*\n\s*RemoveObject\("CheckboxResetNether",false\);\s*\n\s*\})/$1\n$2if(WorldOptions.CheckboxResetEnd)\n$2\{\n$2   WorldOptions.CheckboxResetEnd.visible = false;\n$2   RemoveObject("CheckboxResetEnd",false);\n$2\}/;

$n += $m =~ s/(\n(\s*)WorldOptions\.CheckboxResetNether\.y = _loc3_;)/$1\n$2WorldOptions.CheckboxResetEnd.y = WorldOptions.CheckboxResetNether.y + _loc4_;/;
my $moved = ($m =~ s/= WorldOptions\.CheckboxResetNether\.y \+ _loc4_;/= WorldOptions.CheckboxResetEnd.y + _loc4_;/g);
$m =~ s/WorldOptions\.CheckboxResetEnd\.y = WorldOptions\.CheckboxResetEnd\.y \+ _loc4_;/WorldOptions.CheckboxResetEnd.y = WorldOptions.CheckboxResetNether.y + _loc4_;/;
die "menu patch failed ($n edits, $moved moves)\n" unless $n == 3 && $moved >= 2;
spit($menu, $m);

my $w = slurp($world);
die "world options already patched\n" if $w =~ /CheckboxResetEnd/;
my $k = 0;
$k += $w =~ s/(\n(\s*)public var CheckboxResetNether:(\w+);)/$1\n$2\n$2public var CheckboxResetEnd:$3;/;
$k += $w =~ s/(CheckboxResetNether\.m_objNavDown = )"CheckboxDisableSaving";/$1"CheckboxResetEnd";/;
$k += $w =~ s/(CheckboxDisableSaving\.m_objNavUp = )"CheckboxResetNether";/$1"CheckboxResetEnd";/;
$k += $w =~ s/(\n(\s*)__setProp_CheckboxResetNether_(\w+)\(\);)/$1\n$2__setProp_CheckboxResetEnd();/;
$k += $w =~ s/(\n(\s*)internal function __setProp_CheckboxResetNether_)/\n$2internal function __setProp_CheckboxResetEnd() : *\n$2\{\n$2   CheckboxResetEnd.m_objNavDown = "CheckboxDisableSaving";\n$2   CheckboxResetEnd.m_objNavLeft = "";\n$2   CheckboxResetEnd.m_objNavRight = "";\n$2   CheckboxResetEnd.m_objNavUp = "CheckboxResetNether";\n$2\}\n$2$1/;
die "world options patch failed ($k edits)\n" unless $k == 5;
spit($world, $w);

print "patched $menu and $world\n";

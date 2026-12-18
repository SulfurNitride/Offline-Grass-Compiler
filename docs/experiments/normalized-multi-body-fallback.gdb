set pagination off
set confirm off
set debuginfod enabled off
set $classified = 0
set $exact = 0
break offline/src/NormalizedCollisionSceneProvider.cpp:798
commands
silent
set $classified = $classified + 1
continue
end
break offline/src/CollisionCapsule.cpp:329
commands
silent
set $exact = $exact + 1
set $body = triangle.key.body
set $triangle = triangle.key.triangle
select-frame 2
printf "EXACT %lu %lu %lu\n", index, $body, $triangle
continue
end
run
printf "PROVIDER_CLASSIFICATIONS=%ld EXACT_FALLBACKS=%ld\n", $classified, $exact

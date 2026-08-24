.code

PUBLIC fixture_helper
PUBLIC fixture_post
PUBLIC fixture_wrapper
PUBLIC fixture_after_helper

fixture_helper PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    call fixture_leaf
fixture_post:
    add rsp, 28h
    ret
fixture_helper ENDP

fixture_leaf PROC
    xor eax, eax
    ret
fixture_leaf ENDP

fixture_wrapper PROC
    call fixture_helper
fixture_after_helper:
    ret
fixture_wrapper ENDP

END

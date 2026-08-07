<AutoPilot:project xmlns:AutoPilot="com.autoesl.autopilot.project" top="token_embedding" name="token_embedding_csim">
    <includePaths/>
    <libraryFlag/>
    <files>
        <file name="D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/hls/tb/token_embedding_tb.cpp" sc="0" tb="1" cflags=" -ID:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/hls/include  -DTOKEN_EMBEDDING_COSIM_SMALL -Wno-unknown-pragmas" csimflags=" -Wno-unknown-pragmas" blackbox="false"/>
        <file name="D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/hls/src/token_embedding_kernel.cpp" sc="0" tb="false" cflags="-ID:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/hls/include -DTOKEN_EMBEDDING_COSIM_SMALL" csimflags="" blackbox="false"/>
    </files>
    <solutions>
        <solution name="solution1" status=""/>
    </solutions>
    <Simulation argv="">
        <SimFlow name="csim" setup="false" optimizeCompile="false" clean="false" ldflags="" mflags=""/>
    </Simulation>
</AutoPilot:project>


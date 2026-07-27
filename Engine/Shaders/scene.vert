        #version 330 core
        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec3 aNormal;
        layout (location = 2) in vec2 aUV;
        layout (location = 3) in ivec4 aBoneIndices;
        layout (location = 4) in vec4 aBoneWeights;

        uniform mat4 u_Model;
        uniform mat4 u_ViewProj;
        uniform bool u_RetroEnabled;
        uniform bool u_VertexSnapping;
        uniform float u_VertexSnapStrength;
        uniform vec2 u_InternalResolution;
        uniform bool u_SkinningEnabled;
        uniform mat4 u_Bones[64];

        out vec3 vNormal;
        out vec3 vWorldPos;
        out vec2 vUV;

        void main()
        {
            mat4 skinMatrix = mat4(1.0);
            if (u_SkinningEnabled && dot(aBoneWeights, vec4(1.0)) > 0.0)
            {
                skinMatrix = mat4(0.0);
                for (int index = 0; index < 4; ++index)
                {
                    if (aBoneIndices[index] >= 0 && aBoneWeights[index] > 0.0)
                        skinMatrix += u_Bones[aBoneIndices[index]] * aBoneWeights[index];
                }
            }
            vec4 skinnedPosition = skinMatrix * vec4(aPos, 1.0);
            vec3 skinnedNormal = mat3(skinMatrix) * aNormal;
            mat3 normalMatrix = transpose(inverse(mat3(u_Model)));
            vNormal = normalMatrix * skinnedNormal;

            vec4 worldPos = u_Model * skinnedPosition;
            vWorldPos = worldPos.xyz;
            vUV = aUV;

            vec4 clipPos = u_ViewProj * worldPos;
            if (u_RetroEnabled && u_VertexSnapping && clipPos.w != 0.0)
            {
                vec2 ndc = clipPos.xy / clipPos.w;
                vec2 snapScale = max(u_InternalResolution / max(u_VertexSnapStrength, 0.001), vec2(1.0));
                ndc = floor(ndc * snapScale) / snapScale;
                clipPos.xy = ndc * clipPos.w;
            }

            gl_Position = clipPos;
        }
    
#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>

#include "overlay_vert.h"
#include "overlay_frag.h"

#include "overlay_cpu.h"

#define EXPORT __attribute__((visibility("default")))
#define MAX_OBJ 16
#define MAX_SC 4
#define MAX_IMG 8
#define MAX_Q 32

#define LISTA(X) \
    X(CreateSwapchainKHR) X(DestroySwapchainKHR) X(GetSwapchainImagesKHR) X(QueuePresentKHR) \
    X(DestroyDevice) X(GetDeviceQueue) X(GetDeviceQueue2) \
    X(CreateImageView) X(DestroyImageView) X(CreateRenderPass) X(DestroyRenderPass) \
    X(CreateFramebuffer) X(DestroyFramebuffer) X(CreateShaderModule) X(DestroyShaderModule) \
    X(CreateDescriptorSetLayout) X(DestroyDescriptorSetLayout) X(CreatePipelineLayout) \
    X(DestroyPipelineLayout) X(CreateGraphicsPipelines) X(DestroyPipeline) \
    X(CreateDescriptorPool) X(DestroyDescriptorPool) X(AllocateDescriptorSets) \
    X(UpdateDescriptorSets) X(CreateBuffer) X(DestroyBuffer) X(GetBufferMemoryRequirements) \
    X(AllocateMemory) X(FreeMemory) X(BindBufferMemory) X(CreateCommandPool) \
    X(DestroyCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) X(EndCommandBuffer) \
    X(ResetCommandBuffer) X(CmdUpdateBuffer) X(CmdPipelineBarrier) X(CmdBeginRenderPass) \
    X(CmdEndRenderPass) X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) \
    X(CmdSetViewport) X(CmdSetScissor) X(CmdDraw) X(CreateSemaphore) X(DestroySemaphore) \
    X(CreateFence) X(DestroyFence) X(WaitForFences) X(ResetFences) X(QueueSubmit)

#define CAMPO(n) PFN_vk##n n;
typedef struct { LISTA(CAMPO) } fn_t;

typedef struct {
    void *clave;
    PFN_vkGetInstanceProcAddr gipa;
    VkInstance inst;
} inst_t;

typedef struct {
    VkImageView vista;
    VkFramebuffer fb;
    VkBuffer buf;
    VkDeviceMemory mem;
    VkDescriptorSet set;
    VkCommandBuffer cmd;
    VkSemaphore sem;
    VkFence fence;
    unsigned int version;
} slot_t;

typedef struct {
    VkSwapchainKHR h;
    VkFormat fmt;
    VkExtent2D ext;
    int listo;
    int fallo;
    unsigned int nimg;
    unsigned int familia;
    VkRenderPass rp;
    VkDescriptorSetLayout dsl;
    VkPipelineLayout pl;
    VkPipeline pipe;
    VkDescriptorPool pool;
    VkCommandPool cpool;
    slot_t slots[MAX_IMG];
} sc_t;

typedef struct {
    void *clave;
    VkDevice dev;
    VkPhysicalDevice pd;
    PFN_vkGetDeviceProcAddr gdpa;
    PFN_vkSetDeviceLoaderData cargar_datos;
    fn_t f;
    VkQueue colas[MAX_Q];
    unsigned int familias[MAX_Q];
    int n_colas;
    sc_t sc[MAX_SC];
    int n_sc;
} disp_t;

typedef struct {
    float fb[2];
    float origen[2];
    float escala;
    unsigned int srgb;
    unsigned int w;
    unsigned int h;
} push_t;

static inst_t insts[MAX_OBJ];
static disp_t disps[MAX_OBJ];
static int n_insts, n_disps;

void *memcpy(void *d, const void *s, unsigned long n)
{
    unsigned char *a = d;
    const unsigned char *b = s;
    while (n--) *a++ = *b++;
    return d;
}

void *memset(void *d, int c, unsigned long n)
{
    unsigned char *a = d;
    while (n--) *a++ = (unsigned char)c;
    return d;
}

static int igual(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static inst_t *buscar_inst(void *clave)
{
    for (int i = 0; i < n_insts; i++) if (insts[i].clave == clave) return &insts[i];
    return n_insts ? &insts[0] : 0;
}

static disp_t *buscar_disp(void *clave)
{
    for (int i = 0; i < n_disps; i++) if (disps[i].clave == clave) return &disps[i];
    return 0;
}

static sc_t *buscar_sc(disp_t *d, VkSwapchainKHR h)
{
    for (int i = 0; i < d->n_sc; i++) if (d->sc[i].h == h) return &d->sc[i];
    return 0;
}

static void liberar_sc(disp_t *d, sc_t *s)
{
    VkDevice dev = d->dev;
    fn_t *f = &d->f;
    if (s->listo) {
        for (unsigned int i = 0; i < s->nimg; i++) {
            slot_t *l = &s->slots[i];
            if (l->fence) f->WaitForFences(dev, 1, &l->fence, VK_TRUE, ESPERA_NS);
        }
    }
    for (unsigned int i = 0; i < MAX_IMG; i++) {
        slot_t *l = &s->slots[i];
        if (l->fence) f->DestroyFence(dev, l->fence, 0);
        if (l->sem) f->DestroySemaphore(dev, l->sem, 0);
        if (l->fb) f->DestroyFramebuffer(dev, l->fb, 0);
        if (l->vista) f->DestroyImageView(dev, l->vista, 0);
        if (l->buf) f->DestroyBuffer(dev, l->buf, 0);
        if (l->mem) f->FreeMemory(dev, l->mem, 0);
    }
    if (s->cpool) f->DestroyCommandPool(dev, s->cpool, 0);
    if (s->pool) f->DestroyDescriptorPool(dev, s->pool, 0);
    if (s->pipe) f->DestroyPipeline(dev, s->pipe, 0);
    if (s->pl) f->DestroyPipelineLayout(dev, s->pl, 0);
    if (s->dsl) f->DestroyDescriptorSetLayout(dev, s->dsl, 0);
    if (s->rp) f->DestroyRenderPass(dev, s->rp, 0);
    VkSwapchainKHR h = s->h;
    VkFormat fmt = s->fmt;
    VkExtent2D ext = s->ext;
    memset(s, 0, sizeof(*s));
    s->h = h;
    s->fmt = fmt;
    s->ext = ext;
}

static unsigned int familia_cola(disp_t *d, VkQueue q)
{
    for (int i = 0; i < d->n_colas; i++) if (d->colas[i] == q) return d->familias[i];
    return 0xffffffffu;
}

static int tipo_memoria(const VkPhysicalDeviceMemoryProperties *mp, unsigned int bits)
{
    for (unsigned int i = 0; i < mp->memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) return (int)i;
    for (unsigned int i = 0; i < mp->memoryTypeCount; i++)
        if (bits & (1u << i)) return (int)i;
    return -1;
}

static int preparar(disp_t *d, sc_t *s, unsigned int familia)
{
    VkDevice dev = d->dev;
    fn_t *f = &d->f;
    inst_t *in = buscar_inst(*(void **)d->pd);
    if (!in) return 0;

    PFN_vkGetPhysicalDeviceMemoryProperties gmp = (PFN_vkGetPhysicalDeviceMemoryProperties)in->gipa(in->inst, "vkGetPhysicalDeviceMemoryProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties gqf = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)in->gipa(in->inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    if (!gmp || !gqf) return 0;

    VkQueueFamilyProperties qf[16];
    unsigned int nq = 16;
    gqf(d->pd, &nq, qf);
    if (familia >= nq || !(qf[familia].queueFlags & VK_QUEUE_GRAPHICS_BIT)) return 0;
    VkPhysicalDeviceMemoryProperties mp;
    gmp(d->pd, &mp);

    unsigned int n = MAX_IMG;
    VkImage imgs[MAX_IMG];
    VkResult r = f->GetSwapchainImagesKHR(dev, s->h, &n, imgs);
    if (r != VK_SUCCESS || n == 0) return 0;
    s->nimg = n;
    s->familia = familia;

    VkAttachmentDescription ad;
    memset(&ad, 0, sizeof ad);
    ad.format = s->fmt;
    ad.samples = VK_SAMPLE_COUNT_1_BIT;
    ad.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    ad.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    ad.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    ad.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    ad.initialLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    ad.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ar = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sp;
    memset(&sp, 0, sizeof sp);
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = 1;
    sp.pColorAttachments = &ar;
    VkSubpassDependency dep;
    memset(&dep, 0, sizeof dep);
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo rpi;
    memset(&rpi, 0, sizeof rpi);
    rpi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpi.attachmentCount = 1;
    rpi.pAttachments = &ad;
    rpi.subpassCount = 1;
    rpi.pSubpasses = &sp;
    rpi.dependencyCount = 1;
    rpi.pDependencies = &dep;
    if (f->CreateRenderPass(dev, &rpi, 0, &s->rp) != VK_SUCCESS) return 0;

    VkDescriptorSetLayoutBinding lb;
    memset(&lb, 0, sizeof lb);
    lb.binding = 0;
    lb.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    lb.descriptorCount = 1;
    lb.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo dli;
    memset(&dli, 0, sizeof dli);
    dli.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dli.bindingCount = 1;
    dli.pBindings = &lb;
    if (f->CreateDescriptorSetLayout(dev, &dli, 0, &s->dsl) != VK_SUCCESS) return 0;

    VkPushConstantRange pcr = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push_t) };
    VkPipelineLayoutCreateInfo pli;
    memset(&pli, 0, sizeof pli);
    pli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pli.setLayoutCount = 1;
    pli.pSetLayouts = &s->dsl;
    pli.pushConstantRangeCount = 1;
    pli.pPushConstantRanges = &pcr;
    if (f->CreatePipelineLayout(dev, &pli, 0, &s->pl) != VK_SUCCESS) return 0;

    VkShaderModule mv = 0, mf = 0;
    VkShaderModuleCreateInfo smi;
    memset(&smi, 0, sizeof smi);
    smi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smi.codeSize = sizeof SPV_VERT;
    smi.pCode = SPV_VERT;
    if (f->CreateShaderModule(dev, &smi, 0, &mv) != VK_SUCCESS) return 0;
    smi.codeSize = sizeof SPV_FRAG;
    smi.pCode = SPV_FRAG;
    if (f->CreateShaderModule(dev, &smi, 0, &mf) != VK_SUCCESS) { f->DestroyShaderModule(dev, mv, 0); return 0; }

    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof st);
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = mv;
    st[0].pName = "main";
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = mf;
    st[1].pName = "main";
    VkPipelineVertexInputStateCreateInfo vi;
    memset(&vi, 0, sizeof vi);
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo ia;
    memset(&ia, 0, sizeof ia);
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    VkPipelineViewportStateCreateInfo vp;
    memset(&vp, 0, sizeof vp);
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs;
    memset(&rs, 0, sizeof rs);
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms;
    memset(&ms, 0, sizeof ms);
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState ba;
    memset(&ba, 0, sizeof ba);
    ba.blendEnable = VK_TRUE;
    ba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    ba.colorBlendOp = VK_BLEND_OP_ADD;
    ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    ba.alphaBlendOp = VK_BLEND_OP_ADD;
    ba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
    VkPipelineColorBlendStateCreateInfo cb;
    memset(&cb, 0, sizeof cb);
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1;
    cb.pAttachments = &ba;
    VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo ds;
    memset(&ds, 0, sizeof ds);
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    ds.dynamicStateCount = 2;
    ds.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo gp;
    memset(&gp, 0, sizeof gp);
    gp.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gp.stageCount = 2;
    gp.pStages = st;
    gp.pVertexInputState = &vi;
    gp.pInputAssemblyState = &ia;
    gp.pViewportState = &vp;
    gp.pRasterizationState = &rs;
    gp.pMultisampleState = &ms;
    gp.pColorBlendState = &cb;
    gp.pDynamicState = &ds;
    gp.layout = s->pl;
    gp.renderPass = s->rp;
    gp.subpass = 0;
    r = f->CreateGraphicsPipelines(dev, 0, 1, &gp, 0, &s->pipe);
    f->DestroyShaderModule(dev, mv, 0);
    f->DestroyShaderModule(dev, mf, 0);
    if (r != VK_SUCCESS) return 0;

    VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, n };
    VkDescriptorPoolCreateInfo dpi;
    memset(&dpi, 0, sizeof dpi);
    dpi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpi.maxSets = n;
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    if (f->CreateDescriptorPool(dev, &dpi, 0, &s->pool) != VK_SUCCESS) return 0;

    VkCommandPoolCreateInfo cpi;
    memset(&cpi, 0, sizeof cpi);
    cpi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpi.queueFamilyIndex = familia;
    if (f->CreateCommandPool(dev, &cpi, 0, &s->cpool) != VK_SUCCESS) return 0;

    VkCommandBuffer cmds[MAX_IMG];
    VkCommandBufferAllocateInfo cai;
    memset(&cai, 0, sizeof cai);
    cai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cai.commandPool = s->cpool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = n;
    if (f->AllocateCommandBuffers(dev, &cai, cmds) != VK_SUCCESS) return 0;

    for (unsigned int i = 0; i < n; i++) {
        slot_t *l = &s->slots[i];
        l->cmd = cmds[i];
        if (d->cargar_datos) d->cargar_datos(dev, l->cmd);

        VkImageViewCreateInfo vci;
        memset(&vci, 0, sizeof vci);
        vci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vci.image = imgs[i];
        vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vci.format = s->fmt;
        vci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        vci.subresourceRange.levelCount = 1;
        vci.subresourceRange.layerCount = 1;
        if (f->CreateImageView(dev, &vci, 0, &l->vista) != VK_SUCCESS) return 0;

        VkFramebufferCreateInfo fci;
        memset(&fci, 0, sizeof fci);
        fci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fci.renderPass = s->rp;
        fci.attachmentCount = 1;
        fci.pAttachments = &l->vista;
        fci.width = s->ext.width;
        fci.height = s->ext.height;
        fci.layers = 1;
        if (f->CreateFramebuffer(dev, &fci, 0, &l->fb) != VK_SUCCESS) return 0;

        VkBufferCreateInfo bci;
        memset(&bci, 0, sizeof bci);
        bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bci.size = OBYTES;
        bci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (f->CreateBuffer(dev, &bci, 0, &l->buf) != VK_SUCCESS) return 0;
        VkMemoryRequirements req;
        f->GetBufferMemoryRequirements(dev, l->buf, &req);
        int tm = tipo_memoria(&mp, req.memoryTypeBits);
        if (tm < 0) return 0;
        VkMemoryAllocateInfo mai;
        memset(&mai, 0, sizeof mai);
        mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        mai.allocationSize = req.size;
        mai.memoryTypeIndex = (unsigned int)tm;
        if (f->AllocateMemory(dev, &mai, 0, &l->mem) != VK_SUCCESS) return 0;
        if (f->BindBufferMemory(dev, l->buf, l->mem, 0) != VK_SUCCESS) return 0;

        VkDescriptorSetAllocateInfo dai;
        memset(&dai, 0, sizeof dai);
        dai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dai.descriptorPool = s->pool;
        dai.descriptorSetCount = 1;
        dai.pSetLayouts = &s->dsl;
        if (f->AllocateDescriptorSets(dev, &dai, &l->set) != VK_SUCCESS) return 0;
        VkDescriptorBufferInfo dbi = { l->buf, 0, OBYTES };
        VkWriteDescriptorSet w;
        memset(&w, 0, sizeof w);
        w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.dstSet = l->set;
        w.descriptorCount = 1;
        w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        w.pBufferInfo = &dbi;
        f->UpdateDescriptorSets(dev, 1, &w, 0, 0);

        VkSemaphoreCreateInfo sci;
        memset(&sci, 0, sizeof sci);
        sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (f->CreateSemaphore(dev, &sci, 0, &l->sem) != VK_SUCCESS) return 0;
        VkFenceCreateInfo fei;
        memset(&fei, 0, sizeof fei);
        fei.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fei.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (f->CreateFence(dev, &fei, 0, &l->fence) != VK_SUCCESS) return 0;
        l->version = 0;
    }
    s->listo = 1;
    return 1;
}

static int es_srgb(VkFormat f)
{
    return f == VK_FORMAT_R8G8B8A8_SRGB || f == VK_FORMAT_B8G8R8A8_SRGB || f == VK_FORMAT_A8B8G8R8_SRGB_PACK32;
}

static VkSemaphore dibujar(disp_t *d, VkQueue q, const VkPresentInfoKHR *pi)
{
    sc_t *s = buscar_sc(d, pi->pSwapchains[0]);
    if (!s || s->fallo || pi->waitSemaphoreCount > 8) return 0;
    unsigned int fam = familia_cola(d, q);
    if (fam == 0xffffffffu) return 0;
    if (!s->listo) {
        if (!preparar(d, s, fam)) {
            liberar_sc(d, s);
            s->fallo = 1;
            return 0;
        }
    }
    if (fam != s->familia) return 0;
    unsigned int idx = pi->pImageIndices[0];
    if (idx >= s->nimg) return 0;

    fn_t *f = &d->f;
    VkDevice dev = d->dev;
    slot_t *l = &s->slots[idx];
    if (f->WaitForFences(dev, 1, &l->fence, VK_TRUE, ESPERA_NS) != VK_SUCCESS) { s->fallo = 1; return 0; }
    f->ResetFences(dev, 1, &l->fence);
    f->ResetCommandBuffer(l->cmd, 0);

    VkCommandBufferBeginInfo bi;
    memset(&bi, 0, sizeof bi);
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    f->BeginCommandBuffer(l->cmd, &bi);

    if (l->version != ov_version) {
        f->CmdUpdateBuffer(l->cmd, l->buf, 0, OBYTES, ov);
        VkMemoryBarrier mb;
        memset(&mb, 0, sizeof mb);
        mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        f->CmdPipelineBarrier(l->cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &mb, 0, 0, 0, 0);
        l->version = ov_version;
    }

    VkRenderPassBeginInfo rb;
    memset(&rb, 0, sizeof rb);
    rb.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rb.renderPass = s->rp;
    rb.framebuffer = l->fb;
    rb.renderArea.extent = s->ext;
    f->CmdBeginRenderPass(l->cmd, &rb, VK_SUBPASS_CONTENTS_INLINE);
    f->CmdBindPipeline(l->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->pipe);
    VkViewport vpt = { 0, 0, (float)s->ext.width, (float)s->ext.height, 0.0f, 1.0f };
    VkRect2D sci = { { 0, 0 }, s->ext };
    f->CmdSetViewport(l->cmd, 0, 1, &vpt);
    f->CmdSetScissor(l->cmd, 0, 1, &sci);
    f->CmdBindDescriptorSets(l->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->pl, 0, 1, &l->set, 0, 0);
    unsigned int esc = (s->ext.height + 539) / 1080;
    if (esc < 1) esc = 1;
    push_t pc;
    pc.fb[0] = (float)s->ext.width;
    pc.fb[1] = (float)s->ext.height;
    pc.origen[0] = 8.0f * (float)esc;
    pc.origen[1] = 8.0f * (float)esc;
    pc.escala = (float)esc;
    pc.srgb = es_srgb(s->fmt);
    pc.w = OW;
    pc.h = OH;
    f->CmdPushConstants(l->cmd, s->pl, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
    f->CmdDraw(l->cmd, 4, 1, 0, 0);
    f->CmdEndRenderPass(l->cmd);
    f->EndCommandBuffer(l->cmd);

    VkPipelineStageFlags etapas[8];
    for (unsigned int i = 0; i < 8; i++) etapas[i] = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si;
    memset(&si, 0, sizeof si);
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.waitSemaphoreCount = pi->waitSemaphoreCount;
    si.pWaitSemaphores = pi->pWaitSemaphores;
    si.pWaitDstStageMask = etapas;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &l->cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &l->sem;
    if (f->QueueSubmit(q, 1, &si, l->fence) != VK_SUCCESS) {
        s->fallo = 1;
        return 0;
    }
    return l->sem;
}

static VkResult VKAPI_CALL hk_present(VkQueue q, const VkPresentInfoKHR *pi)
{
    disp_t *d = buscar_disp(*(void **)q);
    marcar_frame();
    refrescar();
    if (d->n_sc && pi->swapchainCount == 1 && !oculto) {
        VkSemaphore sem = dibujar(d, q, pi);
        if (sem) {
            VkPresentInfoKHR p2 = *pi;
            p2.waitSemaphoreCount = 1;
            p2.pWaitSemaphores = &sem;
            return d->f.QueuePresentKHR(q, &p2);
        }
    }
    return d->f.QueuePresentKHR(q, pi);
}

static VKAPI_ATTR VkResult VKAPI_CALL hk_crear_swapchain(VkDevice dev, const VkSwapchainCreateInfoKHR *ci, const VkAllocationCallbacks *al, VkSwapchainKHR *out)
{
    disp_t *d = buscar_disp(*(void **)dev);
    VkSwapchainCreateInfoKHR c = *ci;
    c.imageUsage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    VkResult r = d->f.CreateSwapchainKHR(dev, &c, al, out);
    if (r == VK_SUCCESS && d->n_sc < MAX_SC) {
        sc_t *s = &d->sc[d->n_sc++];
        memset(s, 0, sizeof *s);
        s->h = *out;
        s->fmt = ci->imageFormat;
        s->ext = ci->imageExtent;
    }
    return r;
}

static VKAPI_ATTR void VKAPI_CALL hk_destruir_swapchain(VkDevice dev, VkSwapchainKHR h, const VkAllocationCallbacks *al)
{
    disp_t *d = buscar_disp(*(void **)dev);
    sc_t *s = buscar_sc(d, h);
    if (s) {
        liberar_sc(d, s);
        *s = d->sc[d->n_sc - 1];
        d->n_sc--;
    }
    d->f.DestroySwapchainKHR(dev, h, al);
}

static void anotar_cola(disp_t *d, VkQueue q, unsigned int familia)
{
    if (!q || d->n_colas >= MAX_Q) return;
    for (int i = 0; i < d->n_colas; i++) if (d->colas[i] == q) return;
    d->colas[d->n_colas] = q;
    d->familias[d->n_colas++] = familia;
}

static VKAPI_ATTR void VKAPI_CALL hk_get_cola(VkDevice dev, uint32_t familia, uint32_t indice, VkQueue *out)
{
    disp_t *d = buscar_disp(*(void **)dev);
    d->f.GetDeviceQueue(dev, familia, indice, out);
    anotar_cola(d, *out, familia);
}

static VKAPI_ATTR void VKAPI_CALL hk_get_cola2(VkDevice dev, const VkDeviceQueueInfo2 *info, VkQueue *out)
{
    disp_t *d = buscar_disp(*(void **)dev);
    d->f.GetDeviceQueue2(dev, info, out);
    anotar_cola(d, *out, info->queueFamilyIndex);
}

static VKAPI_ATTR void VKAPI_CALL hk_destruir_dev(VkDevice dev, const VkAllocationCallbacks *al)
{
    void *clave = *(void **)dev;
    disp_t *d = buscar_disp(clave);
    for (int i = 0; i < d->n_sc; i++) liberar_sc(d, &d->sc[i]);
    PFN_vkDestroyDevice real = d->f.DestroyDevice;
    for (int i = 0; i < n_disps; i++) {
        if (disps[i].clave == clave) {
            disps[i] = disps[n_disps - 1];
            n_disps--;
            break;
        }
    }
    real(dev, al);
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL hk_gdpa(VkDevice dev, const char *nombre)
{
    disp_t *d = buscar_disp(*(void **)dev);
    if (igual(nombre, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)hk_gdpa;
    if (d) {
        if (d->f.QueuePresentKHR && igual(nombre, "vkQueuePresentKHR")) return (PFN_vkVoidFunction)hk_present;
        if (igual(nombre, "vkDestroyDevice")) return (PFN_vkVoidFunction)hk_destruir_dev;
        if (d->f.CreateSwapchainKHR && igual(nombre, "vkCreateSwapchainKHR")) return (PFN_vkVoidFunction)hk_crear_swapchain;
        if (d->f.DestroySwapchainKHR && igual(nombre, "vkDestroySwapchainKHR")) return (PFN_vkVoidFunction)hk_destruir_swapchain;
        if (d->f.GetDeviceQueue && igual(nombre, "vkGetDeviceQueue")) return (PFN_vkVoidFunction)hk_get_cola;
        if (d->f.GetDeviceQueue2 && igual(nombre, "vkGetDeviceQueue2")) return (PFN_vkVoidFunction)hk_get_cola2;
    }
    return d ? d->gdpa(dev, nombre) : 0;
}

static VKAPI_ATTR VkResult VKAPI_CALL hk_crear_dev(VkPhysicalDevice pd, const VkDeviceCreateInfo *ci, const VkAllocationCallbacks *al, VkDevice *out)
{
    VkLayerDeviceCreateInfo *li = (VkLayerDeviceCreateInfo *)ci->pNext;
    while (li && !(li->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && li->function == VK_LAYER_LINK_INFO))
        li = (VkLayerDeviceCreateInfo *)li->pNext;
    if (!li) return VK_ERROR_INITIALIZATION_FAILED;
    PFN_vkSetDeviceLoaderData cargar = 0;
    for (VkLayerDeviceCreateInfo *lc = (VkLayerDeviceCreateInfo *)ci->pNext; lc; lc = (VkLayerDeviceCreateInfo *)lc->pNext) {
        if (lc->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO && lc->function == VK_LOADER_DATA_CALLBACK) {
            cargar = lc->u.pfnSetDeviceLoaderData;
            break;
        }
    }
    inst_t *in = buscar_inst(*(void **)pd);
    PFN_vkGetInstanceProcAddr gipa = li->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr gdpa = li->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    li->u.pLayerInfo = li->u.pLayerInfo->pNext;
    PFN_vkCreateDevice crear = (PFN_vkCreateDevice)gipa(in ? in->inst : 0, "vkCreateDevice");
    if (!crear) return VK_ERROR_INITIALIZATION_FAILED;
    VkResult r = crear(pd, ci, al, out);
    if (r != VK_SUCCESS || n_disps >= MAX_OBJ) return r;
    disp_t *d = &disps[n_disps++];
    memset(d, 0, sizeof *d);
    d->clave = *(void **)(*out);
    d->dev = *out;
    d->pd = pd;
    d->gdpa = gdpa;
    d->cargar_datos = cargar;
#define CARGAR(n) d->f.n = (PFN_vk##n)gdpa(*out, "vk" #n);
    LISTA(CARGAR)
#undef CARGAR
    abrir_shm();
    return r;
}

static VKAPI_ATTR VkResult VKAPI_CALL hk_crear_inst(const VkInstanceCreateInfo *ci, const VkAllocationCallbacks *al, VkInstance *out)
{
    VkLayerInstanceCreateInfo *li = (VkLayerInstanceCreateInfo *)ci->pNext;
    while (li && !(li->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO && li->function == VK_LAYER_LINK_INFO))
        li = (VkLayerInstanceCreateInfo *)li->pNext;
    if (!li) return VK_ERROR_INITIALIZATION_FAILED;
    PFN_vkGetInstanceProcAddr gipa = li->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    li->u.pLayerInfo = li->u.pLayerInfo->pNext;
    PFN_vkCreateInstance crear = (PFN_vkCreateInstance)gipa(0, "vkCreateInstance");
    if (!crear) return VK_ERROR_INITIALIZATION_FAILED;
    VkResult r = crear(ci, al, out);
    if (r != VK_SUCCESS || n_insts >= MAX_OBJ) return r;
    inst_t *in = &insts[n_insts++];
    in->clave = *(void **)(*out);
    in->gipa = gipa;
    in->inst = *out;
    return r;
}

static VKAPI_ATTR void VKAPI_CALL hk_destruir_inst(VkInstance inst, const VkAllocationCallbacks *al)
{
    void *clave = *(void **)inst;
    inst_t *in = buscar_inst(clave);
    PFN_vkDestroyInstance real = (PFN_vkDestroyInstance)in->gipa(inst, "vkDestroyInstance");
    for (int i = 0; i < n_insts; i++) {
        if (insts[i].clave == clave) {
            insts[i] = insts[n_insts - 1];
            n_insts--;
            break;
        }
    }
    real(inst, al);
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL hk_gipa(VkInstance inst, const char *nombre)
{
    if (igual(nombre, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)hk_gipa;
    if (igual(nombre, "vkCreateInstance")) return (PFN_vkVoidFunction)hk_crear_inst;
    if (igual(nombre, "vkCreateDevice")) return (PFN_vkVoidFunction)hk_crear_dev;
    if (igual(nombre, "vkDestroyInstance")) return (PFN_vkVoidFunction)hk_destruir_inst;
    if (igual(nombre, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)hk_gdpa;
    inst_t *in = inst ? buscar_inst(*(void **)inst) : 0;
    return in ? in->gipa(inst, nombre) : 0;
}

EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface *p)
{
    if (p->loaderLayerInterfaceVersion >= 2) {
        p->sType = LAYER_NEGOTIATE_INTERFACE_STRUCT;
        p->pNext = 0;
        p->pfnGetInstanceProcAddr = hk_gipa;
        p->pfnGetDeviceProcAddr = hk_gdpa;
        p->pfnGetPhysicalDeviceProcAddr = 0;
    }
    if (p->loaderLayerInterfaceVersion > 2) p->loaderLayerInterfaceVersion = 2;
    return VK_SUCCESS;
}

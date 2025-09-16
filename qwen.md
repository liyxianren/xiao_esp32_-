通义千问VL模型可以根据您传入的图片来进行回答。

应用场景
图像问答：描述图像中的内容或者对其进行分类打标，如识别人物、地点、花鸟鱼虫等。

数学题目解答：解答图像中的数学问题，适用于中小学、大学以及成人教育阶段。

视频理解：分析视频内容，如对具体事件进行定位并获取时间戳，或生成关键时间段的摘要。

物体定位：定位图像中的物体，返回外边界矩形框的左上角、右下角坐标或者中心点坐标。

文档解析：将图像类的文档（如扫描件/图片PDF）解析为 QwenVL HTML格式，该格式不仅能精准识别文本，还能获取图像、表格等元素的位置信息。

文字识别与信息抽取：识别图像中的文字、公式，或者抽取票据、证件、表单中的信息，支持格式化输出文本；可识别的语言有中文、英语、日语、韩语、阿拉伯语、越南语、法语、德语、意大利语、西班牙语和俄语。

访问视觉模型可以在线体验图片理解能力。为提高模型效果，建议您根据实际的业务需求选择应用示例的推荐提示词。

模型列表与计费
阿里云百炼平台提供了商业版和开源版两种模型；相对于开源版，商业版模型会持续更新和升级，具有最新的能力。

qwen-vl-max、qwen-vl-plus模型已支持上下文缓存（ Context Cache ）和结构化输出。
商业版模型开源版模型
通义千问VL-Max系列通义千问VL-Plus系列
通义千问VL系列能力最强的模型。以下模型均属于Qwen2.5-VL系列。

模型名称

版本

上下文长度

最大输入

最大输出

输入成本

输出成本

免费额度

（注）

（Token数）

（每千Token）

qwen-vl-max

相比qwen-vl-plus再次提升视觉推理和指令遵循能力，在更多复杂任务中提供最佳性能。
当前与qwen-vl-max-2025-04-08能力相同
稳定版

131,072

129,024

单图最大16384
8,192

0.003元

Batch调用半价

0.009元

Batch调用半价

各100万Token

有效期：百炼开通后90天内

qwen-vl-max-latest

始终与最新快照版能力相同
最新版

0.0016元

Batch调用半价

0.004元

Batch调用半价

qwen-vl-max-2025-08-13

又称qwen-vl-max-0813
视觉理解指标全面提升，数学、推理、物体识别、多语言处理能力显著增强。
快照版

0.0016元

0.004元

qwen-vl-max-2025-04-08

又称qwen-vl-max-0408
增强数学和推理能力
0.003元

0.009元

qwen-vl-max-2025-04-02

又称qwen-vl-max-0402
显著提高解决复杂数学问题的准确性
qwen-vl-max-2025-01-25

又称qwen-vl-max-0125
升级至Qwen2.5-VL系列，扩展上下文至128k，显著增强图像和视频的理解能力
更多历史快照模型

图像与视频转换为Token的规则

模型选型建议
通义千问VL-Max模型的视觉理解能力最强；通义千问VL-Plus模型在效果、成本上比较均衡，如果您暂时不确定使用某种模型，可以优先尝试使用通义千问VL-Plus模型。

若图像中涉及复杂的数学推理问题，建议使用QVQ模型解决。QVQ是视觉推理模型，支持视觉输入及思维链输出，在数学、编程、视觉分析、创作以及通用任务上表现更强。

若处理文字提取任务，可使用通义千问OCR模型解决。通义千问OCR是文字提取专有模型，能够识别多种文字，专注于文档、表格、试题、手写体文字等类型图像的文字提取能力。

如何使用
前提条件
已获取API Key并配置API Key到环境变量。

如果通过 SDK 进行调用，需安装最新版SDK。

如果在子业务空间内操作，确保该子业务空间已被授予模型调用权限。

快速开始
下面是理解在线图像（通过URL指定，非本地图像）的示例代码。了解如何传入本地文件和图像限制。

OpenAI兼容DashScope
PythonNode.jscurl
 
curl --location 'https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions' \
--header "Authorization: Bearer $DASHSCOPE_API_KEY" \
--header 'Content-Type: application/json' \
--data '{
  "model": "qwen-vl-max",
  "messages": [
  {"role":"system",
  "content":[
    {"type": "text", "text": "You are a helpful assistant."}]},
  {
    "role": "user",
    "content": [
      {"type": "image_url", "image_url": {"url": "https://help-static-aliyun-doc.aliyuncs.com/file-manage-files/zh-CN/20241022/emyrja/dog_and_girl.jpeg"}},
      {"type": "text", "text": "图中描绘的是什么景象?"}
    ]
  }]
}'
返回结果
 
{
  "choices": [
    {
      "message": {
        "content": "这张图片展示了一位女士和一只狗在海滩上互动。女士坐在沙滩上，微笑着与狗握手。背景是大海和天空，阳光洒在她们身上，营造出温暖的氛围。狗戴着项圈，显得很温顺。",
        "role": "assistant"
      },
      "finish_reason": "stop",
      "index": 0,
      "logprobs": null
    }
  ],
  "object": "chat.completion",
  "usage": {
    "prompt_tokens": 1270,
    "completion_tokens": 54,
    "total_tokens": 1324
  },
  "created": 1725948561,
  "system_fingerprint": null,
  "model": "qwen-vl-max",
  "id": "chatcmpl-0fd66f46-b09e-9164-a84f-3ebbbedbac15"
}
多轮对话（参考历史对话信息）
通义千问VL模型可以参考历史对话信息实现多轮对话，您需要维护一个messages 数组，将每一轮的对话历史以及新的指令添加到 messages 数组中。

OpenAI兼容DashScope
PythonNode.jscurl
 
from openai import OpenAI
import os

client = OpenAI(
    # 若没有配置环境变量，请用百炼API Key将下行替换为：api_key="sk-xxx"
    api_key=os.getenv("DASHSCOPE_API_KEY"),
    base_url="https://dashscope.aliyuncs.com/compatible-mode/v1"
)
messages = [
    {
        "role": "system",
        "content": [{"type": "text", "text": "You are a helpful assistant."}]},
    {
        "role": "user",
        "content": [
            {
                "type": "image_url",
                "image_url": {
                    "url": "https://help-static-aliyun-doc.aliyuncs.com/file-manage-files/zh-CN/20241022/emyrja/dog_and_girl.jpeg"
                },
            },
            {"type": "text", "text": "图中描绘的是什么景象？"},
        ],
    }
]
completion = client.chat.completions.create(
    model="qwen-vl-max-latest",  # 此处以qwen-vl-max-latest为例，可按需更换模型名称。模型列表：https://help.aliyun.com/zh/model-studio/models
    messages=messages,
    )
print(f"第一轮输出：{completion.choices[0].message.content}")
assistant_message = completion.choices[0].message
messages.append(assistant_message.model_dump())
messages.append({
        "role": "user",
        "content": [
        {
            "type": "text",
            "text": "做一首诗描述这个场景"
        }
        ]
    })
completion = client.chat.completions.create(
    model="qwen-vl-max-latest",
    messages=messages,
    )
print(f"第二轮输出：{completion.choices[0].message.content}")
返回结果
 
第一轮输出：这是一张在海滩上拍摄的照片。照片中，一位穿着格子衬衫的女士坐在沙滩上，与一只戴着项圈的金毛犬互动。背景是大海和天空，阳光洒在她们身上，营造出温暖的氛围。
第二轮输出：沙滩上，阳光洒，
女子与犬，笑语哗。
海浪轻拍，风儿吹，
快乐时光，心儿醉。
流式输出
大模型接收到输入后，会逐步生成中间结果，最终结果由这些中间结果拼接而成。这种一边生成一边输出中间结果的方式称为流式输出。采用流式输出时，您可以在模型进行输出的同时阅读，减少等待模型回复的时间。

OpenAI兼容DashScope
通过 OpenAI 兼容方式开启流式输出十分方便，只需在请求参数中设置stream参数为true即可。

流式输出默认不会返回本次请求所使用的 Token 量。您可以通过设置stream_options参数为{"include_usage": True}，使最后一个返回的 chunk 包含本次请求所使用的 Token 量。
PythonNode.jscurl
 
from openai import OpenAI
import os

client = OpenAI(
    # 若没有配置环境变量，请用百炼API Key将下行替换为：api_key="sk-xxx"
    api_key=os.getenv("DASHSCOPE_API_KEY"),
    base_url="https://dashscope.aliyuncs.com/compatible-mode/v1",
)

completion = client.chat.completions.create(
    model="qwen-vl-max-latest",  # 此处以qwen-vl-max-latest为例，可按需更换模型名称。模型列表：https://help.aliyun.com/zh/model-studio/models
    messages=[
	{"role": "system",
         "content": [{"type":"text","text": "You are a helpful assistant."}]},
        {"role": "user",
         "content": [{"type": "image_url",
                    "image_url": {"url": "https://help-static-aliyun-doc.aliyuncs.com/file-manage-files/zh-CN/20241022/emyrja/dog_and_girl.jpeg"},},
                    {"type": "text", "text": "图中描绘的是什么景象？"}]}],
    stream=True
)
full_content = ""
print("流式输出内容为：")
for chunk in completion:
    # 如果stream_options.include_usage为True，则最后一个chunk的choices字段为空列表，需要跳过（可以通过chunk.usage获取 Token 使用量）
    if chunk.choices and chunk.choices[0].delta.content != "":
        full_content += chunk.choices[0].delta.content
        print(chunk.choices[0].delta.content)
print(f"完整内容为：{full_content}")
返回结果
 
流式输出内容为：

图
中
描绘
的是
一个
女人
......
温暖
和谐
的
氛围
。
完整内容为：图中描绘的是一个女人和一只狗在海滩上互动的场景。女人坐在沙滩上，微笑着与狗握手，显得非常开心。背景是大海和天空，阳光洒在她们身上，营造出一种温暖和谐的氛围。
高分辨率图像理解
您可以通过设置vl_high_resolution_images参数为true，将通义千问VL模型的单图Token上限从1280提升至16384：





参数值

单图Token上限

描述

使用场景

True

16384

表示模型的单图Token上限为16384，超过该值的图像会被缩放，直到图像的Token小于16384。

模型能直接处理更高像素的图像，能理解更多的图像细节。同时处理速度会降低，Token用量也会增加

内容丰富、需要关注细节的场景

False（默认值）

1280

表示模型的单图Token的上限为1280，超过该值的图像会被缩放，直到图像的Token小于1280。

模型的处理速度会提升，Token用量较少

细节较少、只需用模型理解大致信息或对速度有较高要求的场景

支持设置vl_high_resolution_image的模型

vl_high_resolution_images参数仅支持DashScope SDK及HTTP方式下使用。
PythonJavacurl
 
import os
import dashscope

messages = [
    {
        "role": "user",
        "content": [
            {"image": "https://help-static-aliyun-doc.aliyuncs.com/file-manage-files/zh-CN/20250212/earbrt/vcg_VCG211286867973_RF.jpg"},
            {"text": "这张图表现了什么内容?"}
        ]
    }
]

response = dashscope.MultiModalConversation.call(
    # 若没有配置环境变量，请用百炼API Key将下行替换为：api_key="sk-xxx"
    api_key=os.getenv('DASHSCOPE_API_KEY'),
    model='qwen-vl-max-latest',  # 此处以qwen-vl-max-latest为例，可按需更换模型名称。模型列表：https://help.aliyun.com/zh/model-studio/models
    messages=messages,
    vl_high_resolution_images=True
)

print("大模型的回复:\n ",response.output.choices[0].message.content[0]["text"])
print("Token用量情况：","输入总Token：",response.usage["input_tokens"] , "，输入图像Token：" , response.usage["image_tokens"])
返回结果
 
大模型的回复:
  这张图片展示了一个温馨的圣诞装饰场景。图中可以看到以下元素：

1. **圣诞树**：两棵小型的圣诞树，上面覆盖着白色的雪。
2. **驯鹿摆件**：一只棕色的驯鹿摆件，带有大大的鹿角。
3. **蜡烛和烛台**：几个木制的烛台，里面点燃了小蜡烛，散发出温暖的光芒。
4. **圣诞装饰品**：包括金色的球形装饰、松果、红色浆果串等。
5. **圣诞礼物盒**：一个小巧的金色礼物盒，用金色丝带系着。
6. **圣诞字样**：木质的“MERRY CHRISTMAS”字样，增加了节日气氛。
7. **背景**：木质的背景板，给人一种自然和温暖的感觉。

整体氛围非常温馨和喜庆，充满了浓厚的圣诞节气息。
Token用量情况： 输入总Token： 5368 ，输入图像Token： 5342
多图像输入
通义千问VL 模型支持单次请求传入多张图片进行综合分析，所有图像的总Token数需在模型的最大输入之内，可传入图像的最大数量请参考图像数量限制。

以下是理解多张在线图像（通过URL指定，非本地图像）的示例代码。了解如何传入本地文件和图像限制。

OpenAI兼容DashScope
PythonNode.jscurl
 
import os
from openai import OpenAI

client = OpenAI(
    api_key=os.getenv("DASHSCOPE_API_KEY"),
    base_url="https://dashscope.aliyuncs.com/compatible-mode/v1",
)
completion = client.chat.completions.create(
    model="qwen-vl-max-latest", # 此处以qwen-vl-max-latest为例，可按需更换模型名称。模型列表：https://help.aliyun.com/zh/model-studio/models
    messages=[
       {"role":"system","content":[{"type": "text", "text": "You are a helpful assistant."}]},
       {"role": "user","content": [
           # 第一张图像url，如果传入本地文件，请将url的值替换为图像的Base64编码格式
           {"type": "image_url","image_url": {"url": "https://help-static-aliyun-doc.aliyuncs.com/file-manage-files/zh-CN/20241022/emyrja/dog_and_girl.jpeg"},},
           # 第二张图像url，如果传入本地文件，请将url的值替换为图像的Base64编码格式
           {"type": "image_url","image_url": {"url": "https://dashscope.oss-cn-beijing.aliyuncs.com/images/tiger.png"},},
           {"type": "text", "text": "这些图描绘了什么内容？"},
            ],
        }
    ],
)

print(completion.choices[0].message.content)
返回结果
 
图1中是一位女士和一只拉布拉多犬在海滩上互动的场景。女士穿着格子衬衫，坐在沙滩上，与狗进行握手的动作，背景是海浪和天空，整个画面充满了温馨和愉快的氛围。

图2中是一只老虎在森林中行走的场景。老虎的毛色是橙色和黑色条纹相间，它正向前迈步，周围是茂密的树木和植被，地面上覆盖着落叶，整个画面给人一种野生自然的感觉。
视频理解
部分通义千问VL模型支持对视频内容的理解，文件形式包括图像列表（视频帧）或视频文件。

建议使用性能较优的最新版或近期快照版模型理解视频文件。
视频文件图像列表
视频文件限制

视频大小：

传入公网URL：Qwen2.5-VL系列模型支持传入的视频大小不超过1 GB；其他模型不超过150MB。

传入本地文件时：

使用OpenAI SDK方式，经Base64编码后的视频需小于10MB；

使用DashScope SDK方式，视频本身需小于100MB。详情请参见传入本地文件。

视频时长：

Qwen2.5-VL系列模型：2秒至10分钟；

其他模型：2秒至40秒。

视频格式： MP4、AVI、MKV、MOV、FLV、WMV 等。

视频尺寸：无特定限制，模型处理前会被调整到约60万像素数，更大尺寸的视频文件不会有更好的理解效果。

暂时不支持对视频文件的音频进行理解。

视频抽帧说明

通义千问VL模型通过抽帧来分析视频，抽帧频率决定了模型分析的精细度，不同SDK的控制方式如下：

使用 DashScope SDK：

可通过设置 fps 参数来控制抽帧频率，表示每隔 
fps
1
​
 
秒抽取一帧图像。建议为高速运动场景（如体育赛事、动作电影）设置较大的fps值，为内容静态或较长的视频设置较小的fps值。

使用 OpenAI SDK：

抽帧频率固定为每隔0.5秒抽取一帧，无法通过参数修改。

以下是理解在线视频（通过URL指定）的示例代码。了解如何传入本地文件。

OpenAI兼容DashScope
使用OpenAI SDK或HTTP方式向通义千问VL模型直接输入视频文件时，需要将用户消息中的"type"参数设为"video_url"。
PythonNode.jscurl
 
import os
from openai import OpenAI

client = OpenAI(
    # 若没有配置环境变量，请用百炼API Key将下行替换为：api_key="sk-xxx",
    api_key=os.getenv("DASHSCOPE_API_KEY"),
    base_url="https://dashscope.aliyuncs.com/compatible-mode/v1",
)
completion = client.chat.completions.create(
    model="qwen-vl-max-latest",
    messages=[
        {"role": "system",
         "content": [{"type": "text","text": "You are a helpful assistant."}]},
        {"role": "user","content": [{
            # 直接传入视频文件时，请将type的值设置为video_url
            # 使用OpenAI SDK时，视频文件默认每间隔0.5秒抽取一帧，且不支持修改，如需自定义抽帧频率，请使用DashScope SDK.
            "type": "video_url",            
            "video_url": {"url": "https://help-static-aliyun-doc.aliyuncs.com/file-manage-files/zh-CN/20241115/cqqkru/1.mp4"}},
            {"type": "text","text": "这段视频的内容是什么?"}]
         }]
)
print(completion.choices[0].message.content)
传入本地文件（Base64 编码或文件路径）
通义千问VL 提供两种本地文件上传方式：

Base64 编码上传

文件路径直接上传（传输更稳定，推荐方式）

上传方式：

Base64 编码上传文件路径上传
将文件转换为 Base64 编码字符串，再传入模型。适用于 OpenAI 和 DashScope SDK 及 HTTP 方式

传入 Base64 编码字符串的步骤（以图像为例）

文件编码：将本地图像转换为 Base64 编码；

构建Data URL：格式如下：data:[MIME_type];base64,{base64_image}；

MIME_type需替换为实际的媒体类型，确保与支持的图像表格中MIME Type 的值匹配（如image/jpeg、image/png）；

base64_image为上一步生成的 Base64 字符串；

调用模型：通过image或image_url参数传递Data URL并调用模型。

使用限制：

建议优先选择文件路径上传（稳定性更高），1MB以下的文件也可使用 Base64 编码；

直接传入文件路径时，单张图像或视频帧（图像列表）本身需小于 10MB，单个视频需小于100MB；

Base64编码方式传入时，由于Base64编码会增加数据体积，需保证编码后的单个图像或视频需小于 10MB。

如需压缩文件体积请参见如何将图像或视频压缩到满足要求的大小？
图像视频文件图像列表
文件路径传入Base64 编码传入
OpenAI兼容DashScope
PythonNode.jscurl
将文件转换为 Base64 编码的字符串的方法可参见示例代码；

为了便于展示，代码中的"data:image/png;base64,/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAA..." ，该Base64 编码字符串是截断的。在实际使用中，请务必传入完整的编码字符串。

 
curl --location 'https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions' \
--header "Authorization: Bearer $DASHSCOPE_API_KEY" \
--header 'Content-Type: application/json' \
--data '{
  "model": "qwen-vl-max",
  "messages": [
  {"role":"system",
  "content":[
    {"type": "text", "text": "You are a helpful assistant."}]},
  {
    "role": "user",
    "content": [
      {"type": "image_url", "image_url": {"url": f"data:image/png;base64,/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAA..."}},
      {"type": "text", "text": "图中描绘的是什么景象?"}
    ]
  }]
}'
使用限制
支持的图像
模型支持的图像格式如下表：

需注意使用OpenAI SDK 传入本地图像时，请根据实际的图像格式，将代码中的image/{format}设置为对应的MIME Type值。



图像格式

常见扩展名

MIME Type

BMP

.bmp

image/bmp

JPEG

.jpe, .jpeg, .jpg

image/jpeg

PNG

.png

image/png

TIFF

.tif, .tiff

image/tiff

WEBP

.webp

image/webp

HEIC

.heic

image/heic

图像大小限制
单个图像文件的大小不超过10 MB。其中传入 Base64编码的图像，需保证编码后的图像小于10MB，详情请参见传入本地文件。如需压缩文件体积请参见如何将图像或视频压缩到满足要求的大小？

对单图的像素无严格限制，图像的宽度和高度均应大于10像素，宽高比不应超过200:1或1:200。

模型在进行图像理解前会对图像进行缩放处理。过大的图像不会有更好的理解效果。

点击查看推荐的像素值

图像输入方式
图像的URL链接：需确保URL可被公网访问。

说明
您可以将图像上传到OSS，获取图像的公网URL。

如果要传入的是OSS中读写权限为私有的图像，可使用外网endpoint生成签名URL。该URL允许他人临时访问文件，具体请参见使用预签名URL下载或预览文件。

由于OSS内网与百炼服务不互通，请勿使用OSS内网URL。

您也可以将图像上传到阿里云百炼的免费临时存储空间，获取公网 URL（有效期为 48 小时）。

本地图像文件：传入 Base64 编码数据或直接传入本地文件的路径。

图像数量限制
在多图像输入中，图像数量受模型图文总Token上限（即最大输入）的限制，所有图像的总Token数必须小于模型的最大输入。

如：使用的模型为qwen-vl-max，该模型的最大输入为129024个Token，若传入的图像像素均为1280 × 1280，通过图像转换为Token中的代码计算图像Token数如下：





vl_high_resolution_images

调整后的图像宽高

图像Token数

最多可传入的图像数量（张）

True

1288 x 1288

2118

60

False

980 x 980

1227

105

应用示例
看图做题
信息抽取
物体定位
文档解析
视频理解
API参考
关于通义千问VL模型的输入输出参数，请参见通义千问。

常见问题
如何将图像或视频压缩到满足要求的大小？

通义千问VL是否支持批量提交任务？

通义千问VL是否支持处理PDF、XLSX、XLS、DOC等文本文件？

如何处理模型超时的情况？

通义千问VL可以解答图像中的数学问题吗？

通义千问VL是如何计费的？

相关链接
限流：查看通义千问VL模型的限流条件。

新人免费额度和计费项：查看更多免费额度和计费问题。

错误码
如果模型调用失败并返回报错信息，请参见错误信息进行解决。
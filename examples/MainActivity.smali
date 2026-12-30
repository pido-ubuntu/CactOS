.class public Lorg/cactos/demo/MainActivity;
.super Landroid/app/Activity;
.implements Landroid/view/View$OnClickListener;
.field private count:I

.method public constructor <init>()V
 .locals 0
 invoke-direct {p0}, Landroid/app/Activity;-><init>()V
 return-void
.end method

.method public onCreate(Landroid/os/Bundle;)V
 .locals 2
 invoke-super {p0,p1}, Landroid/app/Activity;->onCreate(Landroid/os/Bundle;)V
 new-instance v0, Landroid/widget/Button;
 invoke-direct {v0,p0}, Landroid/widget/Button;-><init>(Landroid/content/Context;)V
 const-string v1, "Нажми меня"
 invoke-virtual {v0,v1}, Landroid/widget/Button;->setText(Ljava/lang/CharSequence;)V
 invoke-virtual {v0,p0}, Landroid/widget/Button;->setOnClickListener(Landroid/view/View$OnClickListener;)V
 invoke-virtual {p0,v0}, Landroid/app/Activity;->setContentView(Landroid/view/View;)V
 return-void
.end method

.method public onClick(Landroid/view/View;)V
 .locals 1
 check-cast p1, Landroid/widget/Button;
 iget v0,p0,Lorg/cactos/demo/MainActivity;->count:I
 add-int/lit8 v0,v0,1
 iput v0,p0,Lorg/cactos/demo/MainActivity;->count:I
 invoke-static {v0}, Ljava/lang/Integer;->toString(I)Ljava/lang/String;
 move-result-object v0
 invoke-virtual {p1,v0}, Landroid/widget/Button;->setText(Ljava/lang/CharSequence;)V
 return-void
.end method
